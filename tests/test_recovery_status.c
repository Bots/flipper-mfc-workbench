#include "recovery_status.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_labels_recovery_phases(void) {
    assert(strcmp(mfc_recovery_phase_label(MfcRecoveryPhaseInitializing), "Initializing") == 0);
    assert(
        strcmp(mfc_recovery_phase_label(MfcRecoveryPhaseDictionary), "Checking dictionaries") ==
        0);
    assert(strcmp(mfc_recovery_phase_label(MfcRecoveryPhaseCracking), "Recovering keys") == 0);
    assert(strcmp(mfc_recovery_phase_label(MfcRecoveryPhaseComplete), "Complete") == 0);
    assert(strcmp(mfc_recovery_phase_label(MfcRecoveryPhaseError), "Error") == 0);
}

static void test_activity_marker_animates(void) {
    assert(strcmp(mfc_recovery_activity_marker(0), ".") == 0);
    assert(strcmp(mfc_recovery_activity_marker(1), "..") == 0);
    assert(strcmp(mfc_recovery_activity_marker(2), "...") == 0);
    assert(strcmp(mfc_recovery_activity_marker(3), ".") == 0);
}

static void test_recovery_outcomes_distinguish_known_and_new_keys(void) {
    assert(mfc_recovery_outcome(1, 1, 0) == MfcRecoveryOutcomeAlreadyKnown);
    assert(mfc_recovery_outcome(1, 1, 1) == MfcRecoveryOutcomeKeysAdded);
    assert(mfc_recovery_outcome(0, 1, 0) == MfcRecoveryOutcomeNoMatch);
    assert(mfc_recovery_outcome(0, 0, 0) == MfcRecoveryOutcomeNoNonces);
}

int main(void) {
    test_labels_recovery_phases();
    test_activity_marker_animates();
    test_recovery_outcomes_distinguish_known_and_new_keys();
    puts("recovery status tests passed");
    return 0;
}
