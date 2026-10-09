#pragma once

#include <stdbool.h>

typedef enum {
    MfcCardFamilyUnknown,
    MfcCardFamilyMifareClassic,
    MfcCardFamilyUnsupported,
} MfcCardFamily;

MfcCardFamily mfc_card_classify(bool detected_any, bool detected_mifare_classic);
