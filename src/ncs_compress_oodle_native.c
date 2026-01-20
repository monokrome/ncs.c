/*
 * NCS Compression Provider: Native Oodle Library
 *
 * Dynamically loads the official Oodle library (oo2core_*.dll/.so).
 * Supports both compression and decompression.
 */

#include "ncs_compress.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef _WIN32
#include <windows.h>
typedef HMODULE lib_handle_t;
#define LIB_OPEN(path) LoadLibraryA(path)
#define LIB_SYM(handle, name) GetProcAddress(handle, name)
#define LIB_CLOSE(handle) FreeLibrary(handle)
#define LIB_ERROR() "LoadLibrary failed"
#else
#include <dlfcn.h>
typedef void *lib_handle_t;
#define LIB_OPEN(path) dlopen(path, RTLD_LAZY)
#define LIB_SYM(handle, name) dlsym(handle, name)
#define LIB_CLOSE(handle) dlclose(handle)
#define LIB_ERROR() dlerror()
#endif

/* Oodle function signatures */
typedef int (*OodleLZ_Decompress_t)(
    const void *compBuf,
    size_t compBufSize,
    void *rawBuf,
    size_t rawLen,
    int fuzzSafe,
    int checkCRC,
    int verbosity,
    void *decBufBase,
    size_t decBufSize,
    void *fpCallback,
    void *callbackUserData,
    void *decoderMemory,
    size_t decoderMemorySize,
    int threadPhase
);

typedef size_t (*OodleLZ_Compress_t)(
    int compressor,
    const void *rawBuf,
    size_t rawLen,
    void *compBuf,
    int level,
    void *pOptions,
    void *dictionaryBase,
    void *lrm,
    void *scratchMem,
    size_t scratchSize
);

/* Library state */
static lib_handle_t g_oodle_lib = NULL;
static OodleLZ_Decompress_t g_oodle_decompress = NULL;
static OodleLZ_Compress_t g_oodle_compress = NULL;

static ncs_compress_error_t oodle_native_init(void) {
    const char *path = ncs_compress_get_oodle_library_path();
    if (!path) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }

    g_oodle_lib = LIB_OPEN(path);
    if (!g_oodle_lib) {
        fprintf(stderr, "Failed to load Oodle library: %s\n", LIB_ERROR());
        return NCS_COMPRESS_ERROR_LIBRARY_LOAD;
    }

    g_oodle_decompress = (OodleLZ_Decompress_t)LIB_SYM(g_oodle_lib, "OodleLZ_Decompress");
    if (!g_oodle_decompress) {
        fprintf(stderr, "Failed to find OodleLZ_Decompress: %s\n", LIB_ERROR());
        LIB_CLOSE(g_oodle_lib);
        g_oodle_lib = NULL;
        return NCS_COMPRESS_ERROR_LIBRARY_LOAD;
    }

    /* Compression is optional - may not be available in all Oodle versions */
    g_oodle_compress = (OodleLZ_Compress_t)LIB_SYM(g_oodle_lib, "OodleLZ_Compress");

    return NCS_COMPRESS_OK;
}

static void oodle_native_cleanup(void) {
    if (g_oodle_lib) {
        LIB_CLOSE(g_oodle_lib);
        g_oodle_lib = NULL;
    }
    g_oodle_decompress = NULL;
    g_oodle_compress = NULL;
}

static ncs_compress_algorithm_t oodle_native_detect(const uint8_t *data, size_t size) {
    if (!data || size < 2) {
        return NCS_COMPRESS_UNKNOWN;
    }

    /* Oodle compressed blocks start with a type byte */
    uint8_t header = data[0];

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

    /* Default to Kraken for NCS files */
    return NCS_COMPRESS_OODLE_KRAKEN;
}

static ncs_compress_error_t oodle_native_get_decompressed_size(
    const uint8_t *data, size_t size, size_t *out_size
) {
    /* Oodle doesn't have a standard way to get size from compressed data */
    (void)data;
    (void)size;
    (void)out_size;
    return NCS_COMPRESS_ERROR_UNSUPPORTED;
}

static ncs_compress_error_t oodle_native_decompress(
    const uint8_t *src, size_t src_size,
    uint8_t *dst, size_t dst_size,
    size_t *out_size
) {
    if (!g_oodle_decompress) {
        return NCS_COMPRESS_ERROR_NO_PROVIDER;
    }
    if (!src || src_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }
    if (!dst || dst_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_OUTPUT;
    }

    int result = g_oodle_decompress(
        src, src_size,
        dst, dst_size,
        1,      /* fuzzSafe */
        0,      /* checkCRC */
        0,      /* verbosity */
        NULL,   /* decBufBase */
        0,      /* decBufSize */
        NULL,   /* fpCallback */
        NULL,   /* callbackUserData */
        NULL,   /* decoderMemory */
        0,      /* decoderMemorySize */
        0       /* threadPhase */
    );

    if (result <= 0) {
        return NCS_COMPRESS_ERROR_CORRUPT_DATA;
    }

    if (out_size) {
        *out_size = (size_t)result;
    }

    return NCS_COMPRESS_OK;
}

/* Provider definition */
const ncs_compress_provider_t ncs_compress_provider_oodle_native = {
    .name = "oodle-native",
    .supported_algorithms = (1 << NCS_COMPRESS_OODLE_KRAKEN) |
                           (1 << NCS_COMPRESS_OODLE_MERMAID) |
                           (1 << NCS_COMPRESS_OODLE_SELKIE) |
                           (1 << NCS_COMPRESS_OODLE_LEVIATHAN) |
                           (1 << NCS_COMPRESS_OODLE_HYDRA) |
                           (1 << NCS_COMPRESS_LZNA) |
                           (1 << NCS_COMPRESS_BITKNIT),
    .detect = oodle_native_detect,
    .get_decompressed_size = oodle_native_get_decompressed_size,
    .decompress = oodle_native_decompress,
    .init = oodle_native_init,
    .cleanup = oodle_native_cleanup,
};
