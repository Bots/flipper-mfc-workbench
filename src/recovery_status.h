#pragma once

typedef enum {
    MfcRecoveryPhaseInitializing,
    MfcRecoveryPhaseDictionary,
    MfcRecoveryPhaseCracking,
    MfcRecoveryPhaseComplete,
    MfcRecoveryPhaseError,
} MfcRecoveryPhase;

typedef enum {
    MfcRecoveryOutcomeKeysAdded,
    MfcRecoveryOutcomeAlreadyKnown,
    MfcRecoveryOutcomeNoMatch,
    MfcRecoveryOutcomeNoNonces,
} MfcRecoveryOutcome;

const char* mfc_recovery_phase_label(MfcRecoveryPhase phase);
const char* mfc_recovery_activity_marker(unsigned int tick);
MfcRecoveryOutcome
    mfc_recovery_outcome(unsigned int completed, unsigned int total, unsigned int unique_added);
