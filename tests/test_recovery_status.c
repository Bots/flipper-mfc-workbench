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

int main(void) {
    test_labels_recovery_phases();
    test_activity_marker_animates();
    puts("recovery status tests passed");
    return 0;
}
