#pragma once

#include <stdbool.h>

typedef enum {
    MfcWorkflowStepAuthorize,
    MfcWorkflowStepReadCard,
    MfcWorkflowStepUnsupportedCard,
    MfcWorkflowStepCaptureReader,
    MfcWorkflowStepRecoverKeys,
    MfcWorkflowStepVerifyCard,
    MfcWorkflowStepComplete,
} MfcWorkflowStep;

typedef struct {
    bool authorized;
    bool card_present;
    bool card_is_mifare_classic;
    bool reader_nonces_present;
    bool recovered_keys_present;
    bool verified_read_complete;
} MfcWorkflowArtifacts;

MfcWorkflowStep mfc_workflow_next(const MfcWorkflowArtifacts* artifacts);
const char* mfc_workflow_step_label(MfcWorkflowStep step);
