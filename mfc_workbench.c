#include <dialogs/dialogs.h>
#include <furi.h>
#include <furi_hal_random.h>
#include <gui/gui.h>
#include <gui/modules/popup.h>
#include <gui/modules/submenu.h>
#include <gui/view_dispatcher.h>

#include <nfc/nfc.h>
#include <nfc/nfc_device.h>
#include <nfc/nfc_listener.h>
#include <nfc/nfc_poller.h>
#include <nfc/nfc_scanner.h>
#include <nfc/protocols/iso14443_3a/iso14443_3a.h>
#include <nfc/protocols/mf_classic/mf_classic.h>
#include <nfc/protocols/mf_classic/mf_classic_listener.h>
#include <nfc/protocols/mf_classic/mf_classic_poller.h>
#include <storage/storage.h>
#include <toolbox/keys_dict.h>

#include "src/card_classification.h"
#include "src/capture_policy.h"
#include "src/mfkey32_logger.h"
#include "src/mfkey_embedded.h"
#include "src/read_result.h"
#include "src/recovery_status.h"
#include "src/workflow_state.h"

#define NFC_FOLDER       EXT_PATH("nfc")
#define MFKEY32_LOG_PATH EXT_PATH("nfc/.mfkey32.log")
#define NESTED_LOG_PATH  EXT_PATH("nfc/.nested.log")
#define USER_DICT_PATH   EXT_PATH("nfc/assets/mf_classic_dict_user.nfc")
#define SYSTEM_DICT_PATH EXT_PATH("nfc/assets/mf_classic_dict.nfc")

#define VIEW_MENU            0
#define VIEW_SCAN            1
#define FILE_NAME_SIZE       128
#define CAPTURE_TARGET_PAIRS 1U

typedef enum {
    CustomEventScanClassic = 100,
    CustomEventScanUnsupported,
    CustomEventCaptureComplete,
    CustomEventReadProgress,
    CustomEventReadComplete,
    CustomEventReadFailed,
    CustomEventRecoveryProgress,
    CustomEventRecoveryComplete,
} WorkbenchCustomEvent;

typedef enum {
    ActionStatus,
    ActionReadCard,
    ActionCaptureReader,
    ActionRecoverDevice,
    ActionRecoverDesktop,
    ActionVerify,
    ActionAbout,
} WorkbenchAction;

typedef struct {
    Gui* gui;
    ViewDispatcher* dispatcher;
    Submenu* menu;
    Popup* popup;
    FuriString* popup_text;

    Storage* storage;
    DialogsApp* dialogs;
    Nfc* nfc;
    NfcScanner* scanner;
    bool scan_active;
    NfcListener* listener;
    Mfkey32Logger* mfkey32_logger;
    bool capture_active;
    NfcPoller* poller;
    NfcDevice* read_device;
    MfClassicData* read_seed;
    KeysDict* read_dict;
    bool read_active;
    uint8_t read_sectors;
    uint8_t read_keys;
    uint8_t read_total_sectors;
    MfcMfkeyEngine* recovery_engine;
    FuriTimer* recovery_timer;
    bool recovery_active;
    uint32_t recovery_tick;
} WorkbenchApp;

static void stop_scan(WorkbenchApp* app);
static void stop_capture(WorkbenchApp* app);
static void stop_card_read(WorkbenchApp* app);

static bool path_exists(WorkbenchApp* app, const char* path) {
    return storage_common_stat(app->storage, path, NULL) == FSE_OK;
}

typedef struct {
    MfcCardFamily family;
    bool complete;
} SavedCardInspection;

static SavedCardInspection inspect_saved_cards(WorkbenchApp* app) {
    SavedCardInspection inspection = {
        .family = MfcCardFamilyUnknown,
        .complete = false,
    };
    File* directory = storage_file_alloc(app->storage);
    NfcDevice* device = nfc_device_alloc();
    FuriString* path = furi_string_alloc();
    FileInfo info;
    char name[FILE_NAME_SIZE];

    if(storage_dir_open(directory, NFC_FOLDER)) {
        while(storage_dir_read(directory, &info, name, sizeof(name))) {
            size_t length = strlen(name);
            if(!file_info_is_dir(&info) && length > 4 && !strcmp(name + length - 4, ".nfc")) {
                furi_string_printf(path, "%s/%s", NFC_FOLDER, name);
                nfc_device_clear(device);
                if(nfc_device_load(device, furi_string_get_cstr(path))) {
                    if(nfc_device_get_protocol(device) == NfcProtocolMfClassic) {
                        inspection.family = MfcCardFamilyMifareClassic;
                        const MfClassicData* data =
                            nfc_device_get_data(device, NfcProtocolMfClassic);
                        if(mf_classic_is_card_read(data)) {
                            inspection.complete = true;
                            break;
                        }
                        continue;
                    }
                    inspection.family = MfcCardFamilyUnsupported;
                }
            }
        }
    }

    storage_dir_close(directory);
    furi_string_free(path);
    nfc_device_free(device);
    storage_file_free(directory);
    return inspection;
}

static void show_message(
    WorkbenchApp* app,
    const char* header,
    const char* text,
    const char* left,
    const char* right) {
    DialogMessage* message = dialog_message_alloc();
    dialog_message_set_header(message, header, 64, 2, AlignCenter, AlignTop);
    dialog_message_set_text(message, text, 64, 31, AlignCenter, AlignCenter);
    dialog_message_set_buttons(message, left, NULL, right);
    dialog_message_show(app->dialogs, message);
    dialog_message_free(message);
}

static bool confirm_action(WorkbenchApp* app, const char* header, const char* text) {
    DialogMessage* message = dialog_message_alloc();
    dialog_message_set_header(message, header, 64, 2, AlignCenter, AlignTop);
    dialog_message_set_text(message, text, 64, 30, AlignCenter, AlignCenter);
    dialog_message_set_buttons(message, "Back", NULL, "Continue");
    DialogMessageButton result = dialog_message_show(app->dialogs, message);
    dialog_message_free(message);
    return result == DialogMessageButtonRight;
}

static MfcWorkflowArtifacts inspect_artifacts(WorkbenchApp* app) {
    SavedCardInspection card = inspect_saved_cards(app);
    MfcWorkflowArtifacts artifacts = {
        .authorized = true,
        .card_present = card.family != MfcCardFamilyUnknown,
        .card_is_mifare_classic = card.family == MfcCardFamilyMifareClassic,
        .reader_nonces_present = path_exists(app, MFKEY32_LOG_PATH) ||
                                 path_exists(app, NESTED_LOG_PATH),
        .recovered_keys_present = path_exists(app, USER_DICT_PATH),
        .verified_read_complete = card.complete,
    };
    return artifacts;
}

static void show_status(WorkbenchApp* app) {
    MfcWorkflowArtifacts artifacts = inspect_artifacts(app);
    MfcWorkflowStep step = mfc_workflow_next(&artifacts);
    FuriString* text = furi_string_alloc_printf(
        "Card files: %s\nNonce log: %s\nUser keys: %s\n\nNext: %s",
        artifacts.card_present ? "found" : "none",
        artifacts.reader_nonces_present ? "found" : "none",
        artifacts.recovered_keys_present ? "found" : "none",
        mfc_workflow_step_label(step));
    show_message(app, "Workflow status", furi_string_get_cstr(text), "Back", NULL);
    furi_string_free(text);
}

static void recovery_completion_callback(void* context) {
    WorkbenchApp* app = context;
    view_dispatcher_send_custom_event(app->dispatcher, CustomEventRecoveryComplete);
}

static void recovery_timer_callback(void* context) {
    WorkbenchApp* app = context;
    view_dispatcher_send_custom_event(app->dispatcher, CustomEventRecoveryProgress);
}

static void stop_recovery(WorkbenchApp* app) {
    if(app->recovery_timer) furi_timer_stop(app->recovery_timer);
    if(app->recovery_engine) {
        mfc_mfkey_engine_free(app->recovery_engine);
        app->recovery_engine = NULL;
    }
    app->recovery_active = false;
    if(!app->nfc) app->nfc = nfc_alloc();
}

static bool start_recovery(WorkbenchApp* app) {
    if(!path_exists(app, MFKEY32_LOG_PATH) && !path_exists(app, NESTED_LOG_PATH)) {
        show_message(
            app,
            "No captured nonces",
            "Capture an authorized\nreader before starting\nkey recovery.",
            "Back",
            NULL);
        return false;
    }

    stop_scan(app);
    stop_capture(app);
    stop_card_read(app);
    if(app->nfc) {
        nfc_free(app->nfc);
        app->nfc = NULL;
    }

    app->recovery_engine = mfc_mfkey_engine_alloc(recovery_completion_callback, app);
    app->recovery_active = true;
    app->recovery_tick = 0;
    popup_reset(app->popup);
    popup_set_header(app->popup, "Recovering keys", 64, 10, AlignCenter, AlignTop);
    popup_set_text(
        app->popup,
        "Initializing on-device\nCrypto-1 recovery...\nBack cancels",
        64,
        34,
        AlignCenter,
        AlignCenter);
    view_dispatcher_switch_to_view(app->dispatcher, VIEW_SCAN);
    furi_timer_start(app->recovery_timer, furi_ms_to_ticks(1000));
    return mfc_mfkey_engine_start(app->recovery_engine);
}

static void stop_scan(WorkbenchApp* app) {
    if(app->scan_active) {
        nfc_scanner_stop(app->scanner);
        nfc_scanner_free(app->scanner);
        app->scanner = NULL;
        app->scan_active = false;
    }
}

static void stop_capture(WorkbenchApp* app) {
    if(app->listener) {
        nfc_listener_stop(app->listener);
        nfc_listener_free(app->listener);
        app->listener = NULL;
    }

    app->capture_active = false;
    if(app->mfkey32_logger) {
        mfkey32_logger_free(app->mfkey32_logger);
        app->mfkey32_logger = NULL;
    }
}

static void stop_card_read(WorkbenchApp* app) {
    if(app->poller) {
        nfc_poller_stop(app->poller);
        nfc_poller_free(app->poller);
        app->poller = NULL;
    }
    if(app->read_dict) {
        keys_dict_free(app->read_dict);
        app->read_dict = NULL;
    }
    if(app->read_seed) {
        mf_classic_free(app->read_seed);
        app->read_seed = NULL;
    }
    app->read_active = false;
}

static NfcCommand card_read_callback(NfcGenericEvent event, void* context) {
    WorkbenchApp* app = context;
    furi_assert(event.protocol == NfcProtocolMfClassic);
    furi_assert(event.event_data);

    MfClassicPollerEvent* mfc_event = event.event_data;
    switch(mfc_event->type) {
    case MfClassicPollerEventTypeRequestMode: {
        const MfClassicData* detected = nfc_poller_get_data(app->poller);
        mf_classic_copy(app->read_seed, detected);
        app->read_total_sectors = mf_classic_get_total_sectors_num(app->read_seed->type);
        mfc_event->data->poller_mode.mode = MfClassicPollerModeDictAttackStandard;
        mfc_event->data->poller_mode.data = app->read_seed;
        break;
    }
    case MfClassicPollerEventTypeRequestKey: {
        MfClassicKey key = {0};
        const bool provided =
            keys_dict_get_next_key(app->read_dict, key.data, sizeof(MfClassicKey));
        mfc_event->data->key_request_data.key = key;
        mfc_event->data->key_request_data.key_provided = provided;
        break;
    }
    case MfClassicPollerEventTypeNextSector:
    case MfClassicPollerEventTypeKeyAttackStop:
        keys_dict_rewind(app->read_dict);
        break;
    case MfClassicPollerEventTypeDataUpdate:
        app->read_sectors = mfc_event->data->data_update.sectors_read;
        app->read_keys = mfc_event->data->data_update.keys_found;
        view_dispatcher_send_custom_event(app->dispatcher, CustomEventReadProgress);
        break;
    case MfClassicPollerEventTypeSuccess:
        nfc_device_set_data(
            app->read_device, NfcProtocolMfClassic, nfc_poller_get_data(app->poller));
        view_dispatcher_send_custom_event(app->dispatcher, CustomEventReadComplete);
        return NfcCommandStop;
    case MfClassicPollerEventTypeFail:
        view_dispatcher_send_custom_event(app->dispatcher, CustomEventReadFailed);
        return NfcCommandStop;
    default:
        break;
    }

    return NfcCommandContinue;
}

static KeysDict* open_read_dictionary(void) {
    const char* paths[] = {USER_DICT_PATH, SYSTEM_DICT_PATH};
    for(size_t i = 0; i < COUNT_OF(paths); i++) {
        if(!keys_dict_check_presence(paths[i])) continue;
        KeysDict* dict = keys_dict_alloc(paths[i], KeysDictModeOpenExisting, sizeof(MfClassicKey));
        if(keys_dict_get_total_keys(dict) > 0) return dict;
        keys_dict_free(dict);
    }
    return NULL;
}

static bool start_card_read(WorkbenchApp* app) {
    stop_capture(app);
    stop_card_read(app);

    app->read_dict = open_read_dictionary();
    if(!app->read_dict) {
        show_message(
            app,
            "No key dictionary",
            "Install the NFC system\ndictionary or recover keys\nbefore reading sectors.",
            "Back",
            NULL);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return false;
    }

    app->read_seed = mf_classic_alloc();
    app->poller = nfc_poller_alloc(app->nfc, NfcProtocolMfClassic);
    app->read_sectors = 0;
    app->read_keys = 0;
    app->read_total_sectors = 0;
    app->read_active = true;

    popup_reset(app->popup);
    popup_set_header(app->popup, "Reading source fob", 64, 10, AlignCenter, AlignTop);
    popup_set_text(
        app->popup,
        "Keep the fob against\nthe Flipper\nSectors: 0",
        64,
        34,
        AlignCenter,
        AlignCenter);
    view_dispatcher_switch_to_view(app->dispatcher, VIEW_SCAN);
    nfc_poller_start(app->poller, card_read_callback, app);
    return true;
}

static NfcCommand capture_listener_callback(NfcGenericEvent event, void* context) {
    WorkbenchApp* app = context;
    furi_assert(event.protocol == NfcProtocolMfClassic);
    furi_assert(event.event_data);

    MfClassicListenerEvent* mfc_event = event.event_data;
    if(mfc_event->type == MfClassicListenerEventTypeAuthContextPartCollected) {
        mfkey32_logger_add_nonce(app->mfkey32_logger, &mfc_event->data->auth_context);
        if(mfc_capture_should_finish(
               mfkey32_logger_get_params_num(app->mfkey32_logger), CAPTURE_TARGET_PAIRS)) {
            view_dispatcher_send_custom_event(app->dispatcher, CustomEventCaptureComplete);
        }
    }

    return NfcCommandContinue;
}

static void start_capture(WorkbenchApp* app) {
    stop_scan(app);
    stop_capture(app);

    Iso14443_3aData iso3_data = {
        .uid_len = 7,
        .uid = {0},
        .atqa = {0x44, 0x00},
        .sak = 0x08,
    };
    iso3_data.uid[0] = 0x04;
    furi_hal_random_fill_buf(&iso3_data.uid[1], iso3_data.uid_len - 1);

    MfClassicData* mfc_data = mf_classic_alloc();
    mfc_data->type = MfClassicType4k;
    iso14443_3a_copy(mfc_data->iso14443_3a_data, &iso3_data);

    app->mfkey32_logger = mfkey32_logger_alloc(iso14443_3a_get_cuid(&iso3_data));
    app->listener = nfc_listener_alloc(app->nfc, NfcProtocolMfClassic, mfc_data);
    mf_classic_free(mfc_data);

    popup_reset(app->popup);
    popup_set_header(app->popup, "Capturing reader", 64, 10, AlignCenter, AlignTop);
    popup_set_text(
        app->popup,
        "Hold Flipper against\nthe authorized reader\nuntil capture completes",
        64,
        34,
        AlignCenter,
        AlignCenter);
    view_dispatcher_switch_to_view(app->dispatcher, VIEW_SCAN);

    app->capture_active = true;
    nfc_listener_start(app->listener, capture_listener_callback, app);
}

static void scan_callback(NfcScannerEvent event, void* context) {
    WorkbenchApp* app = context;
    if(event.type != NfcScannerEventTypeDetected) return;

    bool has_mifare_classic = false;
    for(size_t i = 0; i < event.data.protocol_num; i++) {
        if(event.data.protocols[i] == NfcProtocolMfClassic) {
            has_mifare_classic = true;
            break;
        }
    }

    MfcCardFamily family = mfc_card_classify(event.data.protocol_num > 0, has_mifare_classic);
    uint32_t custom_event = family == MfcCardFamilyMifareClassic ? CustomEventScanClassic :
                                                                   CustomEventScanUnsupported;
    view_dispatcher_send_custom_event(app->dispatcher, custom_event);
}

static void start_scan(WorkbenchApp* app) {
    popup_reset(app->popup);
    popup_set_header(app->popup, "Scanning fob", 64, 10, AlignCenter, AlignTop);
    popup_set_text(
        app->popup, "Hold it against the\nFlipper's back", 64, 34, AlignCenter, AlignCenter);
    view_dispatcher_switch_to_view(app->dispatcher, VIEW_SCAN);

    app->scanner = nfc_scanner_alloc(app->nfc);
    app->scan_active = true;
    nfc_scanner_start(app->scanner, scan_callback, app);
}

static bool save_read_device(WorkbenchApp* app, FuriString* saved_path) {
    const MfClassicData* data = nfc_device_get_data(app->read_device, NfcProtocolMfClassic);
    size_t uid_len = 0;
    const uint8_t* uid = mf_classic_get_uid(data, &uid_len);
    char filename[64];
    if(!mfc_read_build_filename(uid, uid_len, filename, sizeof(filename))) return false;

    storage_simply_mkdir(app->storage, NFC_FOLDER);
    furi_string_printf(saved_path, "%s/%s", NFC_FOLDER, filename);
    return nfc_device_save(app->read_device, furi_string_get_cstr(saved_path));
}

static bool custom_event_callback(void* context, uint32_t event) {
    WorkbenchApp* app = context;

    if(event == CustomEventRecoveryProgress) {
        if(!app->recovery_active) return true;
        app->recovery_tick++;
        MfcMfkeyStatus status;
        mfc_mfkey_engine_get_status(app->recovery_engine, &status);
        furi_string_printf(
            app->popup_text,
            "%s%s\nElapsed: %lus  ETA: %ds\nKeys: %d  Work: %d/%d",
            mfc_recovery_phase_label(status.phase),
            mfc_recovery_activity_marker(app->recovery_tick),
            app->recovery_tick,
            status.eta_seconds,
            status.unique_cracked,
            status.completed,
            status.total);
        popup_set_text(
            app->popup, furi_string_get_cstr(app->popup_text), 64, 34, AlignCenter, AlignCenter);
        return true;
    }

    if(event == CustomEventRecoveryComplete) {
        if(!app->recovery_active) return true;
        MfcMfkeyStatus status;
        mfc_mfkey_engine_get_status(app->recovery_engine, &status);
        stop_recovery(app);
        popup_reset(app->popup);

        const bool success = status.phase == MfcRecoveryPhaseComplete;
        const char* error_text = status.error == 0 ? "No nonce log found" :
                                 status.error == 1 ? "Nonces already solved" :
                                                     "Not enough free RAM";
        FuriString* text = furi_string_alloc();
        if(success) {
            const MfcRecoveryOutcome outcome =
                mfc_recovery_outcome(status.completed, status.total, status.unique_cracked);
            if(outcome == MfcRecoveryOutcomeKeysAdded) {
                furi_string_printf(
                    text,
                    "Added %d new keys.\nMatched %d/%d nonce pairs.\nRe-read to verify sectors.",
                    status.unique_cracked,
                    status.completed,
                    status.total);
            } else if(outcome == MfcRecoveryOutcomeAlreadyKnown) {
                furi_string_printf(
                    text,
                    "All %d nonce pairs matched\nkeys already in dictionaries.\nNo new keys needed.",
                    status.total);
            } else if(outcome == MfcRecoveryOutcomeNoMatch) {
                furi_string_printf(
                    text,
                    "No valid key recovered.\nMatched %d/%d nonce pairs.\nCapture the reader again.",
                    status.completed,
                    status.total);
            } else {
                furi_string_set_str(text, "No nonce pairs were found.\nCapture the reader first.");
            }
        } else {
            furi_string_set_str(text, error_text);
        }
        show_message(
            app,
            success ? "Recovery complete" : "Recovery failed",
            furi_string_get_cstr(text),
            "Back",
            NULL);
        furi_string_free(text);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return true;
    }

    if(event == CustomEventReadProgress) {
        if(!app->read_active) return true;
        furi_string_printf(
            app->popup_text,
            "Keep the fob against\nthe Flipper\nSectors: %u/%u  Keys: %u",
            app->read_sectors,
            app->read_total_sectors,
            app->read_keys);
        popup_set_text(
            app->popup, furi_string_get_cstr(app->popup_text), 64, 34, AlignCenter, AlignCenter);
        return true;
    }

    if(event == CustomEventReadComplete || event == CustomEventReadFailed) {
        if(!app->read_active) return true;

        const bool poller_succeeded = event == CustomEventReadComplete;
        stop_card_read(app);
        popup_reset(app->popup);

        FuriString* saved_path = furi_string_alloc();
        const bool saved = poller_succeeded && save_read_device(app, saved_path);
        FuriString* result = furi_string_alloc_printf(
            "Sectors: %u/%u\nKeys: %u/%u\n%s",
            app->read_sectors,
            app->read_total_sectors,
            app->read_keys,
            app->read_total_sectors * 2U,
            saved ? furi_string_get_cstr(saved_path) : "Save failed");
        show_message(
            app,
            poller_succeeded ? (saved ? "Source fob saved" : "Read finished") : "Read failed",
            furi_string_get_cstr(result),
            "Back",
            NULL);
        furi_string_free(result);
        furi_string_free(saved_path);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return true;
    }

    if(event == CustomEventCaptureComplete) {
        if(!app->capture_active) return true;

        app->capture_active = false;
        nfc_listener_stop(app->listener);
        nfc_listener_free(app->listener);
        app->listener = NULL;
        storage_simply_mkdir(app->storage, NFC_FOLDER);
        const bool saved = mfkey32_logger_save_params(app->mfkey32_logger, MFKEY32_LOG_PATH);
        mfkey32_logger_free(app->mfkey32_logger);
        app->mfkey32_logger = NULL;

        popup_reset(app->popup);
        show_message(
            app,
            saved ? "Reader captured" : "Save failed",
            saved ? "Authentication pair saved.\nReady for key recovery." :
                    "Could not append the\nMFKey32 nonce log.",
            "Back",
            NULL);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return true;
    }

    if(event != CustomEventScanClassic && event != CustomEventScanUnsupported) return false;

    stop_scan(app);
    popup_reset(app->popup);

    if(event == CustomEventScanClassic) {
        start_card_read(app);
        return true;
    } else {
        show_message(
            app,
            "Not MIFARE Classic",
            "This NFC credential is not\nsupported by the current\nMFKey workflow.",
            "Back",
            NULL);
    }

    view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
    return true;
}

static void menu_callback(void* context, uint32_t index) {
    WorkbenchApp* app = context;
    switch(index) {
    case ActionStatus:
        show_status(app);
        break;
    case ActionReadCard:
        start_scan(app);
        break;
    case ActionCaptureReader:
        if(confirm_action(
               app,
               "Capture reader",
               "Touch the reader only with\npermission. Workbench will\ncapture one auth pair.")) {
            start_capture(app);
        }
        break;
    case ActionRecoverDevice:
        start_recovery(app);
        break;
    case ActionRecoverDesktop:
        show_message(
            app,
            "Desktop handoff",
            "Connect Flipper by USB.\nFrom this repo run:\npython desktop/mfcw.py auto",
            "Back",
            NULL);
        break;
    case ActionVerify:
        if(confirm_action(
               app,
               "Verify recovered keys",
               "Re-read the source fob now.\nWorkbench will report full\nsector and key coverage.")) {
            start_scan(app);
        }
        break;
    case ActionAbout:
        show_message(
            app,
            "MFC Workbench 0.5",
            "For MIFARE Classic cards\nyou own or have explicit\npermission to test. GPLv3.",
            "Back",
            NULL);
        break;
    default:
        break;
    }
}

static bool navigation_callback(void* context) {
    WorkbenchApp* app = context;
    if(app->recovery_active) {
        stop_recovery(app);
        popup_reset(app->popup);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return true;
    }
    if(app->read_active) {
        stop_card_read(app);
        popup_reset(app->popup);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return true;
    }
    if(app->capture_active) {
        stop_capture(app);
        popup_reset(app->popup);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return true;
    }
    if(app->scan_active) {
        stop_scan(app);
        popup_reset(app->popup);
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        return true;
    }
    view_dispatcher_stop(app->dispatcher);
    return true;
}

static WorkbenchApp* app_alloc(void) {
    WorkbenchApp* app = malloc(sizeof(WorkbenchApp));
    app->gui = furi_record_open(RECORD_GUI);
    app->storage = furi_record_open(RECORD_STORAGE);
    app->dialogs = furi_record_open(RECORD_DIALOGS);
    app->nfc = nfc_alloc();
    app->dispatcher = view_dispatcher_alloc();
    app->menu = submenu_alloc();
    app->popup = popup_alloc();
    app->popup_text = furi_string_alloc();
    app->scanner = NULL;
    app->scan_active = false;
    app->listener = NULL;
    app->mfkey32_logger = NULL;
    app->capture_active = false;
    app->poller = NULL;
    app->read_device = nfc_device_alloc();
    app->read_seed = NULL;
    app->read_dict = NULL;
    app->read_active = false;
    app->read_sectors = 0;
    app->read_keys = 0;
    app->read_total_sectors = 0;
    app->recovery_engine = NULL;
    app->recovery_timer = furi_timer_alloc(recovery_timer_callback, FuriTimerTypePeriodic, app);
    app->recovery_active = false;
    app->recovery_tick = 0;

    submenu_set_header(app->menu, "MFC Workbench");
    submenu_add_item(app->menu, "Workflow status", ActionStatus, menu_callback, app);
    submenu_add_item(app->menu, "1. Scan/read source fob", ActionReadCard, menu_callback, app);
    submenu_add_item(app->menu, "2. Capture reader", ActionCaptureReader, menu_callback, app);
    submenu_add_item(
        app->menu, "3A. Recover keys in app", ActionRecoverDevice, menu_callback, app);
    submenu_add_item(app->menu, "3B. Desktop handoff", ActionRecoverDesktop, menu_callback, app);
    submenu_add_item(app->menu, "4. Re-read and verify", ActionVerify, menu_callback, app);
    submenu_add_item(app->menu, "About", ActionAbout, menu_callback, app);

    view_dispatcher_add_view(app->dispatcher, VIEW_MENU, submenu_get_view(app->menu));
    view_dispatcher_add_view(app->dispatcher, VIEW_SCAN, popup_get_view(app->popup));
    view_dispatcher_set_navigation_event_callback(app->dispatcher, navigation_callback);
    view_dispatcher_set_custom_event_callback(app->dispatcher, custom_event_callback);
    view_dispatcher_set_event_callback_context(app->dispatcher, app);
    view_dispatcher_attach_to_gui(app->dispatcher, app->gui, ViewDispatcherTypeFullscreen);
    return app;
}

static void app_free(WorkbenchApp* app) {
    stop_scan(app);
    stop_capture(app);
    stop_card_read(app);
    stop_recovery(app);
    furi_timer_free(app->recovery_timer);
    view_dispatcher_remove_view(app->dispatcher, VIEW_MENU);
    view_dispatcher_remove_view(app->dispatcher, VIEW_SCAN);
    popup_free(app->popup);
    furi_string_free(app->popup_text);
    submenu_free(app->menu);
    view_dispatcher_free(app->dispatcher);
    nfc_device_free(app->read_device);
    if(app->nfc) nfc_free(app->nfc);
    furi_record_close(RECORD_DIALOGS);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_GUI);
    free(app);
}

int32_t mfc_workbench_main(void* context) {
    UNUSED(context);
    WorkbenchApp* app = app_alloc();

    if(confirm_action(
           app,
           "Authorized use only",
           "Continue only for fobs and\nreaders you own or have\nexplicit permission to test.")) {
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_MENU);
        view_dispatcher_run(app->dispatcher);
    }

    app_free(app);
    return 0;
}
