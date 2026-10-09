#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool mfc_read_build_filename(const uint8_t* uid, size_t uid_len, char* output, size_t output_size);
