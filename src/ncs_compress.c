/*
 * NCS Compression Provider Implementation
 *
 * Manages compression providers and provides high-level decompression API.
 */

#define _POSIX_C_SOURCE 200809L

#include "ncs_compress.h"
#include <stdlib.h>
#include <string.h>

/* Provider state */
static const ncs_compress_provider_t *g_provider = NULL;
static int g_initialized = 0;

/* Configuration state for native and exec providers */
static char *g_oodle_library_path = NULL;
static char *g_oodle_exec_command = NULL;
static int g_native_oodle_loaded = 0;
static int g_has_compression = 0;

/* Algorithm names */
static const char *algorithm_names[] = {
    [NCS_COMPRESS_NONE] = "none",
    [NCS_COMPRESS_OODLE_KRAKEN] = "oodle-kraken",
    [NCS_COMPRESS_OODLE_MERMAID] = "oodle-mermaid",
    [NCS_COMPRESS_OODLE_SELKIE] = "oodle-selkie",
    [NCS_COMPRESS_OODLE_LEVIATHAN] = "oodle-leviathan",
    [NCS_COMPRESS_OODLE_HYDRA] = "oodle-hydra",
    [NCS_COMPRESS_LZNA] = "lzna",
    [NCS_COMPRESS_BITKNIT] = "bitknit",
};

/* Error messages */
static const char *error_messages[] = {
    "success",
    "invalid input",
    "invalid output",
    "buffer too small",
    "corrupt data",
    "unsupported algorithm",
    "no provider registered",
    "internal error",
    "failed to load library",
    "external command failed",
    "decompressed size mismatch",
};

ncs_compress_error_t ncs_compress_register(const ncs_compress_provider_t *provider) {
    if (!provider) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }

    /* Initialize provider if it has an init function */
    if (provider->init) {
        ncs_compress_error_t err = provider->init();
        if (err != NCS_COMPRESS_OK) {
            return err;
        }
    }

    g_provider = provider;
    return NCS_COMPRESS_OK;
}

const ncs_compress_provider_t *ncs_compress_get_provider(void) {
    return g_provider;
}

ncs_compress_error_t ncs_compress_init(void) {
    if (g_initialized) {
        return NCS_COMPRESS_OK;
    }

    /* Register built-in providers in order of preference */
#ifdef NCS_USE_LIBOOZ
    ncs_compress_error_t err = ncs_compress_register(&ncs_compress_provider_ooz);
    if (err == NCS_COMPRESS_OK) {
        g_initialized = 1;
        return NCS_COMPRESS_OK;
    }
#endif

    /* No providers available - not an error, just no compression support */
    g_initialized = 1;
    return NCS_COMPRESS_OK;
}

void ncs_compress_cleanup(void) {
    if (g_provider && g_provider->cleanup) {
        g_provider->cleanup();
    }
    g_provider = NULL;
    g_initialized = 0;
    g_native_oodle_loaded = 0;
    g_has_compression = 0;

    if (g_oodle_library_path) {
        free(g_oodle_library_path);
        g_oodle_library_path = NULL;
    }
    if (g_oodle_exec_command) {
        free(g_oodle_exec_command);
        g_oodle_exec_command = NULL;
    }
}

int ncs_compress_available(void) {
    return g_provider != NULL;
}

ncs_compress_error_t ncs_compress_set_oodle_library(const char *path) {
    if (!path) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }

    /* Store path for later use */
    if (g_oodle_library_path) {
        free(g_oodle_library_path);
    }
    g_oodle_library_path = strdup(path);
    if (!g_oodle_library_path) {
        return NCS_COMPRESS_ERROR_INTERNAL;
    }

    /* Try to register native Oodle provider */
    ncs_compress_error_t err = ncs_compress_register(&ncs_compress_provider_oodle_native);
    if (err == NCS_COMPRESS_OK) {
        g_native_oodle_loaded = 1;
        g_has_compression = 1;
    }
    return err;
}

ncs_compress_error_t ncs_compress_set_oodle_exec(const char *command) {
    if (!command) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }

    /* Store command for later use */
    if (g_oodle_exec_command) {
        free(g_oodle_exec_command);
    }
    g_oodle_exec_command = strdup(command);
    if (!g_oodle_exec_command) {
        return NCS_COMPRESS_ERROR_INTERNAL;
    }

    /* Register exec provider if no higher-priority provider is active */
    if (!g_native_oodle_loaded) {
        return ncs_compress_register(&ncs_compress_provider_oodle_exec);
    }
    return NCS_COMPRESS_OK;
}

const char *ncs_compress_get_oodle_library_path(void) {
    return g_oodle_library_path;
}

const char *ncs_compress_get_oodle_exec_command(void) {
    return g_oodle_exec_command;
}

int ncs_compress_has_native_oodle(void) {
    return g_native_oodle_loaded;
}

int ncs_compress_has_compression(void) {
    return g_has_compression;
}

const char *ncs_compress_provider_name(void) {
    if (g_provider) {
        return g_provider->name;
    }
    return "none";
}

ncs_compress_algorithm_t ncs_compress_detect(const uint8_t *data, size_t size) {
    if (!g_provider || !g_provider->detect) {
        return NCS_COMPRESS_UNKNOWN;
    }
    return g_provider->detect(data, size);
}

const char *ncs_compress_algorithm_name(ncs_compress_algorithm_t algorithm) {
    if (algorithm == NCS_COMPRESS_UNKNOWN) {
        return "unknown";
    }
    if (algorithm >= 0 && algorithm < (int)(sizeof(algorithm_names) / sizeof(algorithm_names[0]))) {
        const char *name = algorithm_names[algorithm];
        return name ? name : "unknown";
    }
    return "unknown";
}

ncs_compress_error_t ncs_decompress(const uint8_t *src, size_t src_size,
                                     uint8_t *dst, size_t dst_size,
                                     size_t *out_size) {
    if (!src || src_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }
    if (!dst || dst_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_OUTPUT;
    }
    if (!g_provider) {
        return NCS_COMPRESS_ERROR_NO_PROVIDER;
    }
    if (!g_provider->decompress) {
        return NCS_COMPRESS_ERROR_UNSUPPORTED;
    }

    return g_provider->decompress(src, src_size, dst, dst_size, out_size);
}

ncs_compress_error_t ncs_decompress_alloc(const uint8_t *src, size_t src_size,
                                           size_t expected_size,
                                           uint8_t **out_data, size_t *out_size) {
    if (!src || src_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }
    if (!out_data) {
        return NCS_COMPRESS_ERROR_INVALID_OUTPUT;
    }
    if (!g_provider) {
        return NCS_COMPRESS_ERROR_NO_PROVIDER;
    }

    /* Allocate output buffer with some extra space for safety */
    size_t alloc_size = expected_size + 64;
    uint8_t *buffer = malloc(alloc_size);
    if (!buffer) {
        return NCS_COMPRESS_ERROR_INTERNAL;
    }

    /*
     * Pass expected_size (not alloc_size) to the decompressor.
     * oozlin's Kraken_Decompress requires the exact expected output size.
     */
    size_t decompressed_size = 0;
    ncs_compress_error_t err = ncs_decompress(src, src_size, buffer, expected_size,
                                               &decompressed_size);
    if (err != NCS_COMPRESS_OK) {
        free(buffer);
        return err;
    }

    *out_data = buffer;
    if (out_size) {
        *out_size = decompressed_size;
    }

    return NCS_COMPRESS_OK;
}

const char *ncs_compress_error_string(ncs_compress_error_t error) {
    int idx = -error;
    if (idx >= 0 && idx < (int)(sizeof(error_messages) / sizeof(error_messages[0]))) {
        return error_messages[idx];
    }
    return "unknown error";
}
