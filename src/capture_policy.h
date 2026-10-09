#pragma once

#include <stdbool.h>
#include <stddef.h>

bool mfc_capture_should_finish(size_t completed_pairs, size_t target_pairs);
