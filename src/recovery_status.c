#include "recovery_status.h"

const char* mfc_recovery_phase_label(MfcRecoveryPhase phase) {
    switch(phase) {
    case MfcRecoveryPhaseInitializing:
        return "Initializing";
    case MfcRecoveryPhaseDictionary:
        return "Checking dictionaries";
    case MfcRecoveryPhaseCracking:
        return "Recovering keys";
    case MfcRecoveryPhaseComplete:
        return "Complete";
    case MfcRecoveryPhaseError:
        return "Error";
    default:
        return "Unknown";
    }
}

const char* mfc_recovery_activity_marker(unsigned int tick) {
    static const char* markers[] = {".", "..", "..."};
    return markers[tick % 3U];
}
