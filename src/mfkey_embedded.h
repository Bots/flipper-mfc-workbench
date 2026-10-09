#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "recovery_status.h"

typedef struct MfcMfkeyEngine MfcMfkeyEngine;
typedef void (*MfcMfkeyCompletionCallback)(void* context);

typedef struct {
    MfcRecoveryPhase phase;
    int completed;
    int total;
    int cracked;
    int unique_cracked;
    int eta_seconds;
    int error;
} MfcMfkeyStatus;

MfcMfkeyEngine* mfc_mfkey_engine_alloc(
    MfcMfkeyCompletionCallback completion_callback,
    void* completion_context);
bool mfc_mfkey_engine_start(MfcMfkeyEngine* engine);
void mfc_mfkey_engine_cancel(MfcMfkeyEngine* engine);
void mfc_mfkey_engine_get_status(MfcMfkeyEngine* engine, MfcMfkeyStatus* status);
void mfc_mfkey_engine_free(MfcMfkeyEngine* engine);
