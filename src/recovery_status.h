#pragma once

typedef enum {
    MfcRecoveryPhaseInitializing,
    MfcRecoveryPhaseDictionary,
    MfcRecoveryPhaseCracking,
    MfcRecoveryPhaseComplete,
    MfcRecoveryPhaseError,
} MfcRecoveryPhase;

const char* mfc_recovery_phase_label(MfcRecoveryPhase phase);
const char* mfc_recovery_activity_marker(unsigned int tick);
