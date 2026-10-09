/*
 * Adapted from DarkFlippers/unleashed-firmware
 * applications/main/nfc/helpers/mfkey32_logger.c at
 * c4376900012e6b8b2c9cf1cbf3f99f7b46f68859.
 * GPL-3.0-or-later.
 */
#include "mfkey32_logger.h"

#include <bit_lib/bit_lib.h>
#include <furi.h>
#include <storage/storage.h>
#include <stream/buffered_file_stream.h>
#include <stream/stream.h>

#define MFKEY32_LOGGER_MAX_NONCES_SAVED 100U

typedef struct {
    bool is_filled;
    uint32_t cuid;
    uint8_t sector_num;
    MfClassicKeyType key_type;
    uint32_t nt0;
    uint32_t nr0;
    uint32_t ar0;
    uint32_t nt1;
    uint32_t nr1;
    uint32_t ar1;
} Mfkey32LoggerParams;

struct Mfkey32Logger {
    uint32_t cuid;
    Mfkey32LoggerParams params[MFKEY32_LOGGER_MAX_NONCES_SAVED];
    size_t nonces_saved;
    size_t params_collected;
};

Mfkey32Logger* mfkey32_logger_alloc(uint32_t cuid) {
    Mfkey32Logger* instance = malloc(sizeof(Mfkey32Logger));
    furi_check(instance);
    memset(instance, 0, sizeof(Mfkey32Logger));
    instance->cuid = cuid;
    return instance;
}

void mfkey32_logger_free(Mfkey32Logger* instance) {
    furi_assert(instance);
    free(instance);
}

static bool mfkey32_logger_complete_existing(
    Mfkey32Logger* instance,
    const MfClassicAuthContext* auth_context) {
    const uint8_t sector_num = mf_classic_get_sector_by_block(auth_context->block_num);

    for(size_t i = 0; i < instance->nonces_saved; i++) {
        Mfkey32LoggerParams* params = &instance->params[i];
        if(params->is_filled || params->sector_num != sector_num ||
           params->key_type != auth_context->key_type) {
            continue;
        }

        params->nt1 = bit_lib_bytes_to_num_be(auth_context->nt.data, sizeof(MfClassicNt));
        params->nr1 = bit_lib_bytes_to_num_be(auth_context->nr.data, sizeof(MfClassicNr));
        params->ar1 = bit_lib_bytes_to_num_be(auth_context->ar.data, sizeof(MfClassicAr));
        params->is_filled = true;
        instance->params_collected++;
        return true;
    }

    return false;
}

void mfkey32_logger_add_nonce(Mfkey32Logger* instance, const MfClassicAuthContext* auth_context) {
    furi_assert(instance);
    furi_assert(auth_context);

    if(mfkey32_logger_complete_existing(instance, auth_context) ||
       instance->nonces_saved >= MFKEY32_LOGGER_MAX_NONCES_SAVED) {
        return;
    }

    Mfkey32LoggerParams* params = &instance->params[instance->nonces_saved++];
    params->cuid = instance->cuid;
    params->sector_num = mf_classic_get_sector_by_block(auth_context->block_num);
    params->key_type = auth_context->key_type;
    params->nt0 = bit_lib_bytes_to_num_be(auth_context->nt.data, sizeof(MfClassicNt));
    params->nr0 = bit_lib_bytes_to_num_be(auth_context->nr.data, sizeof(MfClassicNr));
    params->ar0 = bit_lib_bytes_to_num_be(auth_context->ar.data, sizeof(MfClassicAr));
}

size_t mfkey32_logger_get_params_num(const Mfkey32Logger* instance) {
    furi_assert(instance);
    return instance->params_collected;
}

bool mfkey32_logger_save_params(const Mfkey32Logger* instance, const char* path) {
    furi_assert(instance);
    furi_assert(path);
    furi_assert(instance->params_collected > 0);

    bool saved = false;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    Stream* stream = buffered_file_stream_alloc(storage);
    FuriString* line = furi_string_alloc();

    do {
        if(!buffered_file_stream_open(stream, path, FSAM_WRITE, FSOM_OPEN_APPEND)) break;

        saved = true;
        for(size_t i = 0; i < instance->nonces_saved; i++) {
            const Mfkey32LoggerParams* params = &instance->params[i];
            if(!params->is_filled) continue;

            furi_string_printf(
                line,
                "Sec %d key %c cuid %08lx nt0 %08lx nr0 %08lx ar0 %08lx "
                "nt1 %08lx nr1 %08lx ar1 %08lx\n",
                params->sector_num,
                params->key_type == MfClassicKeyTypeA ? 'A' : 'B',
                params->cuid,
                params->nt0,
                params->nr0,
                params->ar0,
                params->nt1,
                params->nr1,
                params->ar1);
            if(!stream_write_string(stream, line)) {
                saved = false;
                break;
            }
        }
    } while(false);

    buffered_file_stream_close(stream);
    stream_free(stream);
    furi_string_free(line);
    furi_record_close(RECORD_STORAGE);
    return saved;
}
