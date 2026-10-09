#include "../src/card_classification.h"

#include <assert.h>
#include <stdio.h>

static void test_no_detection_is_unknown(void) {
    assert(mfc_card_classify(false, false) == MfcCardFamilyUnknown);
}

static void test_non_classic_detection_is_unsupported(void) {
    assert(mfc_card_classify(true, false) == MfcCardFamilyUnsupported);
}

static void test_mifare_classic_detection_is_supported(void) {
    assert(mfc_card_classify(true, true) == MfcCardFamilyMifareClassic);
}

static void test_classic_wins_for_multi_protocol_card(void) {
    assert(mfc_card_classify(true, true) == MfcCardFamilyMifareClassic);
}

int main(void) {
    test_no_detection_is_unknown();
    test_non_classic_detection_is_unsupported();
    test_mifare_classic_detection_is_supported();
    test_classic_wins_for_multi_protocol_card();
    puts("card_classification tests passed");
    return 0;
}
