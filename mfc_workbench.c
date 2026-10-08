#include <dialogs/dialogs.h>
#include <furi.h>
#include <gui/gui.h>
#include <gui/modules/submenu.h>
#include <gui/view_dispatcher.h>
#include <loader/loader.h>
#include <nfc/nfc_device.h>
#include <storage/storage.h>

#include "src/workflow_state.h"

#define NFC_FOLDER       EXT_PATH("nfc")
#define MFKEY32_LOG_PATH EXT_PATH("nfc/.mfkey32.log")
#define NESTED_LOG_PATH  EXT_PATH("nfc/.nested.log")
#define USER_DICT_PATH   EXT_PATH("nfc/assets/mf_classic_dict_user.nfc")
#define MFKEY_APP_PATH   EXT_PATH("apps/NFC/mfkey.fap")

#define VIEW_MENU      0
#define FILE_NAME_SIZE 128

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
    Loader* loader;
    Storage* storage;
    DialogsApp* dialogs;
} WorkbenchApp;

typedef enum {
    SavedCardStatusNone,
    SavedCardStatusMifareClassic,
    SavedCardStatusUnsupported,
} SavedCardStatus;

static bool path_exists(WorkbenchApp* app, const char* path) {
    return storage_common_stat(app->storage, path, NULL) == FSE_OK;
}

static SavedCardStatus inspect_saved_cards(WorkbenchApp* app) {
    SavedCardStatus status = SavedCardStatusNone;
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
                        status = SavedCardStatusMifareClassic;
                        break;
                    }
                    status = SavedCardStatusUnsupported;
                }
            }
        }
    }

    storage_dir_close(directory);
    furi_string_free(path);
    nfc_device_free(device);
    storage_file_free(directory);
    return status;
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

static void launch_then_return(WorkbenchApp* app, const char* target) {
    FuriString* self_path = furi_string_alloc();
    furi_check(loader_get_application_launch_path(app->loader, self_path));
    loader_enqueue_launch(app->loader, target, NULL, LoaderDeferredLaunchFlagGui);
    loader_enqueue_launch(
        app->loader, furi_string_get_cstr(self_path), NULL, LoaderDeferredLaunchFlagGui);
    furi_string_free(self_path);
    view_dispatcher_stop(app->dispatcher);
}

static MfcWorkflowArtifacts inspect_artifacts(WorkbenchApp* app) {
    SavedCardStatus card_status = inspect_saved_cards(app);
    MfcWorkflowArtifacts artifacts = {
        .authorized = true,
        .card_present = card_status != SavedCardStatusNone,
        .card_is_mifare_classic = card_status == SavedCardStatusMifareClassic,
        .reader_nonces_present = path_exists(app, MFKEY32_LOG_PATH) ||
                                 path_exists(app, NESTED_LOG_PATH),
        .recovered_keys_present = path_exists(app, USER_DICT_PATH),
        .verified_read_complete = false,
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

static void menu_callback(void* context, uint32_t index) {
    WorkbenchApp* app = context;
    switch(index) {
    case ActionStatus:
        show_status(app);
        break;
    case ActionReadCard:
        if(confirm_action(
               app,
               "Read source fob",
               "The NFC app opens next.\nChoose Read, hold the fob\nstill, then save the file.")) {
            launch_then_return(app, "NFC");
        }
        break;
    case ActionCaptureReader:
        if(confirm_action(
               app,
               "Capture reader",
               "NFC > Extra Actions >\nDetect Reader. Touch the\nreader only with permission.")) {
            launch_then_return(app, "NFC");
        }
        break;
    case ActionRecoverDevice:
        if(path_exists(app, MFKEY_APP_PATH)) {
            launch_then_return(app, MFKEY_APP_PATH);
        } else {
            show_message(
                app,
                "MFKey not installed",
                "Install MFKey from the\nFlipper Apps Catalog, then\nreturn to this workflow.",
                "Back",
                NULL);
        }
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
               "Open NFC Read again. A full\nsector read confirms the keys\nwere imported successfully.")) {
            launch_then_return(app, "NFC");
        }
        break;
    case ActionAbout:
        show_message(
            app,
            "MFC Workbench 0.1",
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
    view_dispatcher_stop(app->dispatcher);
    return true;
}

static WorkbenchApp* app_alloc(void) {
    WorkbenchApp* app = malloc(sizeof(WorkbenchApp));
    app->gui = furi_record_open(RECORD_GUI);
    app->loader = furi_record_open(RECORD_LOADER);
    app->storage = furi_record_open(RECORD_STORAGE);
    app->dialogs = furi_record_open(RECORD_DIALOGS);
    app->dispatcher = view_dispatcher_alloc();
    app->menu = submenu_alloc();

    submenu_set_header(app->menu, "MFC Workbench");
    submenu_add_item(app->menu, "Workflow status", ActionStatus, menu_callback, app);
    submenu_add_item(app->menu, "1. Read source fob", ActionReadCard, menu_callback, app);
    submenu_add_item(app->menu, "2. Capture reader", ActionCaptureReader, menu_callback, app);
    submenu_add_item(app->menu, "3A. Recover on Flipper", ActionRecoverDevice, menu_callback, app);
    submenu_add_item(app->menu, "3B. Desktop handoff", ActionRecoverDesktop, menu_callback, app);
    submenu_add_item(app->menu, "4. Re-read and verify", ActionVerify, menu_callback, app);
    submenu_add_item(app->menu, "About", ActionAbout, menu_callback, app);

    view_dispatcher_add_view(app->dispatcher, VIEW_MENU, submenu_get_view(app->menu));
    view_dispatcher_set_navigation_event_callback(app->dispatcher, navigation_callback);
    view_dispatcher_set_event_callback_context(app->dispatcher, app);
    view_dispatcher_attach_to_gui(app->dispatcher, app->gui, ViewDispatcherTypeFullscreen);
    return app;
}

static void app_free(WorkbenchApp* app) {
    view_dispatcher_remove_view(app->dispatcher, VIEW_MENU);
    submenu_free(app->menu);
    view_dispatcher_free(app->dispatcher);
    furi_record_close(RECORD_DIALOGS);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_LOADER);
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
