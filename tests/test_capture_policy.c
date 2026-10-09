#include "capture_policy.h"

#include <assert.h>
#include <stdio.h>

static void test_empty_capture_keeps_listening(void) {
    assert(!mfc_capture_should_finish(0, 1));
}

static void test_target_pair_finishes_capture(void) {
    assert(mfc_capture_should_finish(1, 1));
}

static void test_zero_target_is_never_complete(void) {
    assert(!mfc_capture_should_finish(5, 0));
}

int main(void) {
    test_empty_capture_keeps_listening();
    test_target_pair_finishes_capture();
    test_zero_target_is_never_complete();
    puts("capture policy tests passed");
    return 0;
}
