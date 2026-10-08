#include "workflow_state.h"

MfcWorkflowStep mfc_workflow_next(const MfcWorkflowArtifacts* artifacts) {
    if(!artifacts->authorized) return MfcWorkflowStepAuthorize;
    if(!artifacts->card_present) return MfcWorkflowStepReadCard;
    if(!artifacts->card_is_mifare_classic) return MfcWorkflowStepUnsupportedCard;
    if(!artifacts->reader_nonces_present) return MfcWorkflowStepCaptureReader;
    if(!artifacts->recovered_keys_present) return MfcWorkflowStepRecoverKeys;
    if(!artifacts->verified_read_complete) return MfcWorkflowStepVerifyCard;
    return MfcWorkflowStepComplete;
}

const char* mfc_workflow_step_label(MfcWorkflowStep step) {
    switch(step) {
    case MfcWorkflowStepAuthorize:
        return "Confirm authorization";
    case MfcWorkflowStepReadCard:
        return "Read source fob";
    case MfcWorkflowStepUnsupportedCard:
        return "Unsupported credential";
    case MfcWorkflowStepCaptureReader:
        return "Capture reader nonces";
    case MfcWorkflowStepRecoverKeys:
        return "Recover sector keys";
    case MfcWorkflowStepVerifyCard:
        return "Re-read and verify";
    case MfcWorkflowStepComplete:
        return "Ready to emulate";
    default:
        return "Unknown";
    }
}
