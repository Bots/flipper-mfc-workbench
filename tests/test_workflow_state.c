#include "../src/workflow_state.h"

#include <assert.h>
#include <stdio.h>

static void test_requires_authorization_first(void) {
    MfcWorkflowArtifacts artifacts = {0};
    assert(mfc_workflow_next(&artifacts) == MfcWorkflowStepAuthorize);
}

static void test_requests_card_read_after_authorization(void) {
    MfcWorkflowArtifacts artifacts = {.authorized = true};
    assert(mfc_workflow_next(&artifacts) == MfcWorkflowStepReadCard);
}

static void test_rejects_unsupported_card(void) {
    MfcWorkflowArtifacts artifacts = {
        .authorized = true,
        .card_present = true,
        .card_is_mifare_classic = false,
    };
    assert(mfc_workflow_next(&artifacts) == MfcWorkflowStepUnsupportedCard);
}

static void test_requests_reader_capture_for_classic_card(void) {
    MfcWorkflowArtifacts artifacts = {
        .authorized = true,
        .card_present = true,
        .card_is_mifare_classic = true,
    };
    assert(mfc_workflow_next(&artifacts) == MfcWorkflowStepCaptureReader);
}

static void test_requests_recovery_when_nonces_exist(void) {
    MfcWorkflowArtifacts artifacts = {
        .authorized = true,
        .card_present = true,
        .card_is_mifare_classic = true,
        .reader_nonces_present = true,
    };
    assert(mfc_workflow_next(&artifacts) == MfcWorkflowStepRecoverKeys);
}

static void test_requests_verification_when_keys_exist(void) {
    MfcWorkflowArtifacts artifacts = {
        .authorized = true,
        .card_present = true,
        .card_is_mifare_classic = true,
        .reader_nonces_present = true,
        .recovered_keys_present = true,
    };
    assert(mfc_workflow_next(&artifacts) == MfcWorkflowStepVerifyCard);
}

static void test_completes_only_after_verified_read(void) {
    MfcWorkflowArtifacts artifacts = {
        .authorized = true,
        .card_present = true,
        .card_is_mifare_classic = true,
        .reader_nonces_present = true,
        .recovered_keys_present = true,
        .verified_read_complete = true,
    };
    assert(mfc_workflow_next(&artifacts) == MfcWorkflowStepComplete);
}

int main(void) {
    test_requires_authorization_first();
    test_requests_card_read_after_authorization();
    test_rejects_unsupported_card();
    test_requests_reader_capture_for_classic_card();
    test_requests_recovery_when_nonces_exist();
    test_requests_verification_when_keys_exist();
    test_completes_only_after_verified_read();
    puts("workflow_state tests passed");
    return 0;
}
