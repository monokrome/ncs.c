#ifndef NCS_COMPRESS_H
#define NCS_COMPRESS_H

#include <stddef.h>
#include <stdint.h>

/*
 * NCS Compression Abstraction Layer
 *
 * Provides a pluggable interface for compression providers.
 *
 * Provider priority (highest to lowest):
 *   1. Native Oodle DLL/so (if configured via ncs_compress_set_oodle_library)
 *   2. External Oodle exec (if configured via ncs_compress_set_oodle_exec)
 *   3. ooz/oozlin open-source implementation (built-in, decompression only)
 *
 * Native Oodle supports both compression and decompression.
 * ooz/oozlin only supports decompression.
 */

/* Compression algorithm identifiers */
typedef enum {
    NCS_COMPRESS_NONE = 0,
    NCS_COMPRESS_OODLE_KRAKEN = 1,
    NCS_COMPRESS_OODLE_MERMAID = 2,
    NCS_COMPRESS_OODLE_SELKIE = 3,
    NCS_COMPRESS_OODLE_LEVIATHAN = 4,
    NCS_COMPRESS_OODLE_HYDRA = 5,
    NCS_COMPRESS_LZNA = 6,
    NCS_COMPRESS_BITKNIT = 7,
    NCS_COMPRESS_UNKNOWN = 255,
} ncs_compress_algorithm_t;

/* Error codes */
typedef enum {
    NCS_COMPRESS_OK = 0,
    NCS_COMPRESS_ERROR_INVALID_INPUT = -1,
    NCS_COMPRESS_ERROR_INVALID_OUTPUT = -2,
    NCS_COMPRESS_ERROR_BUFFER_TOO_SMALL = -3,
    NCS_COMPRESS_ERROR_CORRUPT_DATA = -4,
    NCS_COMPRESS_ERROR_UNSUPPORTED = -5,
    NCS_COMPRESS_ERROR_NO_PROVIDER = -6,
    NCS_COMPRESS_ERROR_INTERNAL = -7,
    NCS_COMPRESS_ERROR_LIBRARY_LOAD = -8,
    NCS_COMPRESS_ERROR_EXEC_FAILED = -9,
    NCS_COMPRESS_ERROR_SIZE_MISMATCH = -10,
} ncs_compress_error_t;

/* Forward declaration */
typedef struct ncs_compress_provider ncs_compress_provider_t;

/*
 * Compression provider interface
 *
 * Providers implement this interface to support different compression algorithms.
 */
struct ncs_compress_provider {
    /* Provider name (e.g., "libooz", "oodle-sdk") */
    const char *name;

    /* Supported algorithms (bitmask of ncs_compress_algorithm_t) */
    uint32_t supported_algorithms;

    /*
     * Detect compression algorithm from compressed data header.
     *
     * @param data       Compressed data buffer
     * @param size       Size of compressed data
     * @return           Detected algorithm or NCS_COMPRESS_UNKNOWN
     */
    ncs_compress_algorithm_t (*detect)(const uint8_t *data, size_t size);

    /*
     * Get the decompressed size from compressed data header.
     *
     * @param data       Compressed data buffer
     * @param size       Size of compressed data
     * @param out_size   Output: decompressed size (if determinable)
     * @return           NCS_COMPRESS_OK on success, error code otherwise
     */
    ncs_compress_error_t (*get_decompressed_size)(const uint8_t *data, size_t size,
                                                   size_t *out_size);

    /*
     * Decompress data.
     *
     * @param src        Compressed source data
     * @param src_size   Size of compressed data
     * @param dst        Output buffer for decompressed data
     * @param dst_size   Size of output buffer
     * @param out_size   Output: actual decompressed size
     * @return           NCS_COMPRESS_OK on success, error code otherwise
     */
    ncs_compress_error_t (*decompress)(const uint8_t *src, size_t src_size,
                                        uint8_t *dst, size_t dst_size,
                                        size_t *out_size);

    /*
     * Initialize provider (called once at startup).
     * Optional - may be NULL.
     *
     * @return           NCS_COMPRESS_OK on success, error code otherwise
     */
    ncs_compress_error_t (*init)(void);

    /*
     * Cleanup provider (called at shutdown).
     * Optional - may be NULL.
     */
    void (*cleanup)(void);
};

/*
 * Provider registration and management
 */

/* Register a compression provider */
ncs_compress_error_t ncs_compress_register(const ncs_compress_provider_t *provider);

/* Get the currently active provider (may be NULL if none registered) */
const ncs_compress_provider_t *ncs_compress_get_provider(void);

/* Initialize compression subsystem (registers built-in providers) */
ncs_compress_error_t ncs_compress_init(void);

/* Cleanup compression subsystem */
void ncs_compress_cleanup(void);

/*
 * High-level decompression API
 */

/* Check if compression support is available */
int ncs_compress_available(void);

/* Detect compression algorithm from data */
ncs_compress_algorithm_t ncs_compress_detect(const uint8_t *data, size_t size);

/* Get algorithm name as string */
const char *ncs_compress_algorithm_name(ncs_compress_algorithm_t algorithm);

/*
 * Decompress data using registered provider.
 *
 * @param src            Compressed source data
 * @param src_size       Size of compressed data
 * @param dst            Output buffer (caller-allocated)
 * @param dst_size       Size of output buffer
 * @param out_size       Output: actual decompressed size
 * @return               NCS_COMPRESS_OK on success, error code otherwise
 */
ncs_compress_error_t ncs_decompress(const uint8_t *src, size_t src_size,
                                     uint8_t *dst, size_t dst_size,
                                     size_t *out_size);

/*
 * Decompress data, allocating output buffer.
 *
 * @param src            Compressed source data
 * @param src_size       Size of compressed data
 * @param expected_size  Expected decompressed size (from NCS header)
 * @param out_data       Output: allocated buffer (caller must free)
 * @param out_size       Output: actual decompressed size
 * @return               NCS_COMPRESS_OK on success, error code otherwise
 */
ncs_compress_error_t ncs_decompress_alloc(const uint8_t *src, size_t src_size,
                                           size_t expected_size,
                                           uint8_t **out_data, size_t *out_size);

/* Get error message for error code */
const char *ncs_compress_error_string(ncs_compress_error_t error);

/*
 * Native Oodle Library Configuration
 *
 * Load the official Oodle library (oo2core_*.dll on Windows, .so on Linux).
 * When configured, this provider takes priority over ooz/oozlin.
 * Native Oodle supports both compression and decompression.
 */

/*
 * Set path to native Oodle library.
 *
 * @param path       Path to Oodle DLL/so file
 * @return           NCS_COMPRESS_OK on success, error code otherwise
 */
ncs_compress_error_t ncs_compress_set_oodle_library(const char *path);

/*
 * External Oodle Executable Configuration
 *
 * Use an external command for decompression (e.g., "wine /path/to/ooz.exe -d").
 * The command is invoked as: <command> <input_file> <output_file>
 * Useful for Linux systems without native Oodle library.
 */

/*
 * Set external Oodle command.
 *
 * @param command    Command to execute (e.g., "wine /path/to/ooz.exe -d")
 * @return           NCS_COMPRESS_OK on success, error code otherwise
 */
ncs_compress_error_t ncs_compress_set_oodle_exec(const char *command);

/*
 * Capability queries
 */

/* Check if native Oodle library is loaded */
int ncs_compress_has_native_oodle(void);

/* Check if compression (not just decompression) is available */
int ncs_compress_has_compression(void);

/* Get name of the active provider */
const char *ncs_compress_provider_name(void);

/* Get configured Oodle library path (for native provider) */
const char *ncs_compress_get_oodle_library_path(void);

/* Get configured Oodle exec command (for exec provider) */
const char *ncs_compress_get_oodle_exec_command(void);

/*
 * Built-in provider declarations
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ooz/oozlin provider (always available when NCS_USE_LIBOOZ is defined) */
#ifdef NCS_USE_LIBOOZ
extern const ncs_compress_provider_t ncs_compress_provider_ooz;
#endif

/* Native Oodle provider (runtime-loaded) */
extern const ncs_compress_provider_t ncs_compress_provider_oodle_native;

/* External exec provider (runtime-configured) */
extern const ncs_compress_provider_t ncs_compress_provider_oodle_exec;

#ifdef __cplusplus
}
#endif

#endif /* NCS_COMPRESS_H */
