#include "capture_policy.h"

bool mfc_capture_should_finish(size_t completed_pairs, size_t target_pairs) {
    return target_pairs > 0 && completed_pairs >= target_pairs;
}
