#include "read_result.h"

#include <stdio.h>

bool mfc_read_build_filename(const uint8_t* uid, size_t uid_len, char* output, size_t output_size) {
    if(!uid || uid_len == 0 || !output) return false;

    const size_t required = 4U + (uid_len * 2U) + 4U + 1U;
    if(output_size < required) return false;

    size_t offset = (size_t)snprintf(output, output_size, "MFC_");
    for(size_t i = 0; i < uid_len; i++) {
        offset += (size_t)snprintf(output + offset, output_size - offset, "%02X", uid[i]);
    }
    (void)snprintf(output + offset, output_size - offset, ".nfc");
    return true;
}
