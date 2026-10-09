#include "read_result.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_builds_stable_uid_filename(void) {
    const unsigned char uid[] = {0x04, 0xA1, 0x00, 0xFF};
    char name[64];

    assert(mfc_read_build_filename(uid, sizeof(uid), name, sizeof(name)));
    assert(strcmp(name, "MFC_04A100FF.nfc") == 0);
}

static void test_rejects_missing_uid(void) {
    char name[64];
    assert(!mfc_read_build_filename(NULL, 0, name, sizeof(name)));
}

static void test_rejects_small_output_buffer(void) {
    const unsigned char uid[] = {0x01, 0x02, 0x03, 0x04};
    char name[8];
    assert(!mfc_read_build_filename(uid, sizeof(uid), name, sizeof(name)));
}

int main(void) {
    test_builds_stable_uid_filename();
    test_rejects_missing_uid();
    test_rejects_small_output_buffer();
    puts("read result tests passed");
    return 0;
}
