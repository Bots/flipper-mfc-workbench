#include "card_classification.h"

MfcCardFamily mfc_card_classify(bool detected_any, bool detected_mifare_classic) {
    if(!detected_any) return MfcCardFamilyUnknown;
    if(detected_mifare_classic) return MfcCardFamilyMifareClassic;
    return MfcCardFamilyUnsupported;
}
