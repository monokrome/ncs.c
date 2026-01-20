/*
 * NCS Compression Provider: libooz (Oodle decompression)
 *
 * This module provides Oodle/Kraken decompression using the ooz library.
 * Only compiled when NCS_USE_LIBOOZ is defined.
 */

#include "ncs_compress.h"

#ifdef NCS_USE_LIBOOZ

#include <stdlib.h>
#include <string.h>

/*
 * ooz library interface
 *
 * The ooz library provides Kraken_Decompress as the main entry point.
 * It's a C++ function, so we declare it without extern "C".
 */

/*
 * Main ooz decompression function.
 *
 * @param src        Compressed data
 * @param src_len    Length of compressed data
 * @param dst        Output buffer
 * @param dst_len    Expected decompressed size
 * @return           Actual decompressed size, or negative on error
 */
int Kraken_Decompress(const unsigned char *src, size_t src_len,
                      unsigned char *dst, size_t dst_len);

/* Oodle compression magic bytes for detection */
#define OODLE_KRAKEN_MAGIC    0x8C
#define OODLE_MERMAID_MAGIC   0xCC
#define OODLE_SELKIE_MAGIC    0xAC
#define OODLE_LEVIATHAN_MAGIC 0xEC

static ncs_compress_algorithm_t ooz_detect(const uint8_t *data, size_t size) {
    if (!data || size < 2) {
        return NCS_COMPRESS_UNKNOWN;
    }

    /* Oodle compressed blocks start with a type byte */
    uint8_t header = data[0];

    /* Check for various Oodle compression types */
    switch (header & 0xFC) {
        case 0x8C:
            return NCS_COMPRESS_OODLE_KRAKEN;
        case 0xCC:
            return NCS_COMPRESS_OODLE_MERMAID;
        case 0xAC:
            return NCS_COMPRESS_OODLE_SELKIE;
        case 0xEC:
            return NCS_COMPRESS_OODLE_LEVIATHAN;
        default:
            break;
    }

    /*
     * NCS files with compression have the flags field set in the header.
     * The actual compressed data may not have an obvious magic byte,
     * so we assume Kraken if the NCS header indicates compression.
     */
    return NCS_COMPRESS_OODLE_KRAKEN;
}

static ncs_compress_error_t ooz_get_decompressed_size(const uint8_t *data, size_t size,
                                                       size_t *out_size) {
    /*
     * Oodle compressed data doesn't store the decompressed size in a standard way.
     * The NCS file header contains the expected decompressed size, so we rely on that.
     */
    (void)data;
    (void)size;
    (void)out_size;
    return NCS_COMPRESS_ERROR_UNSUPPORTED;
}

static ncs_compress_error_t ooz_decompress(const uint8_t *src, size_t src_size,
                                            uint8_t *dst, size_t dst_size,
                                            size_t *out_size) {
    if (!src || src_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }
    if (!dst || dst_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_OUTPUT;
    }

    int result = Kraken_Decompress(src, src_size, dst, dst_size);

    if (result < 0) {
        return NCS_COMPRESS_ERROR_CORRUPT_DATA;
    }

    if (out_size) {
        *out_size = (size_t)result;
    }

    return NCS_COMPRESS_OK;
}

static ncs_compress_error_t ooz_init(void) {
    /* ooz doesn't require initialization */
    return NCS_COMPRESS_OK;
}

static void ooz_cleanup(void) {
    /* ooz doesn't require cleanup */
}

/* Provider definition - extern "C" for C linkage */
extern "C" const ncs_compress_provider_t ncs_compress_provider_ooz = {
    "libooz",
    (1 << NCS_COMPRESS_OODLE_KRAKEN) |
    (1 << NCS_COMPRESS_OODLE_MERMAID) |
    (1 << NCS_COMPRESS_OODLE_SELKIE) |
    (1 << NCS_COMPRESS_OODLE_LEVIATHAN) |
    (1 << NCS_COMPRESS_LZNA) |
    (1 << NCS_COMPRESS_BITKNIT),
    ooz_detect,
    ooz_get_decompressed_size,
    ooz_decompress,
    ooz_init,
    ooz_cleanup,
};

#endif /* NCS_USE_LIBOOZ */
