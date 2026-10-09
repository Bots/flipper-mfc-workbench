#include "mfkey_embedded.h"

#include <furi.h>

#include "../vendor/mfkey/mfkey.h"

void mfkey(ProgramState* program_state);

struct MfcMfkeyEngine {
    ProgramState state;
    FuriThread* thread;
    MfcMfkeyCompletionCallback completion_callback;
    void* completion_context;
    bool started;
};

static int32_t mfc_mfkey_worker(void* context) {
    MfcMfkeyEngine* engine = context;
    engine->state.mfkey_state = Initializing;
    mfkey(&engine->state);
    if(engine->completion_callback) {
        engine->completion_callback(engine->completion_context);
    }
    return 0;
}

MfcMfkeyEngine* mfc_mfkey_engine_alloc(
    MfcMfkeyCompletionCallback completion_callback,
    void* completion_context) {
    MfcMfkeyEngine* engine = malloc(sizeof(MfcMfkeyEngine));
    furi_check(engine);
    memset(engine, 0, sizeof(MfcMfkeyEngine));
    engine->completion_callback = completion_callback;
    engine->completion_context = completion_context;
    engine->state.mfkey_state = Ready;
    engine->thread = furi_thread_alloc_ex("MFCRecovery", 4096, mfc_mfkey_worker, engine);
    furi_thread_set_priority(engine->thread, FuriThreadPriorityLow);
    return engine;
}

bool mfc_mfkey_engine_start(MfcMfkeyEngine* engine) {
    furi_assert(engine);
    if(engine->started) return false;
    engine->started = true;
    furi_thread_start(engine->thread);
    return true;
}

void mfc_mfkey_engine_cancel(MfcMfkeyEngine* engine) {
    furi_assert(engine);
    if(!engine->started) return;
    engine->state.close_thread_please = true;
    furi_thread_join(engine->thread);
    engine->started = false;
}

void mfc_mfkey_engine_get_status(MfcMfkeyEngine* engine, MfcMfkeyStatus* status) {
    furi_assert(engine);
    furi_assert(status);

    status->completed = engine->state.num_completed;
    status->total = engine->state.total;
    status->cracked = engine->state.cracked;
    status->unique_cracked = engine->state.unique_cracked;
    status->eta_seconds = engine->state.eta_total;
    status->error = engine->state.err;

    switch(engine->state.mfkey_state) {
    case DictionaryAttack:
        status->phase = MfcRecoveryPhaseDictionary;
        break;
    case MFKeyAttack:
        status->phase = MfcRecoveryPhaseCracking;
        break;
    case Complete:
        status->phase = MfcRecoveryPhaseComplete;
        break;
    case Error:
        status->phase = MfcRecoveryPhaseError;
        break;
    default:
        status->phase = MfcRecoveryPhaseInitializing;
        break;
    }
}

void mfc_mfkey_engine_free(MfcMfkeyEngine* engine) {
    if(!engine) return;
    mfc_mfkey_engine_cancel(engine);
    furi_thread_free(engine->thread);
    free(engine);
}
