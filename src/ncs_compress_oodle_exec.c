/*
 * NCS Compression Provider: External Oodle Executable
 *
 * Uses an external command for decompression (e.g., "wine /path/to/ooz.exe -d").
 * The command is invoked as: <command> <input_file> <output_file>
 */

#define _POSIX_C_SOURCE 200809L

#include "ncs_compress.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#define mkstemp(template) _mktemp_s(template, strlen(template) + 1)
#else
#include <unistd.h>
#include <sys/wait.h>
#endif

/* Create a temporary file and write data to it */
static int write_temp_file(const char *prefix, const uint8_t *data, size_t size,
                           char *path_out, size_t path_size) {
#ifdef _WIN32
    char temp_dir[MAX_PATH];
    if (!GetTempPathA(MAX_PATH, temp_dir)) {
        return -1;
    }
    snprintf(path_out, path_size, "%s%s_XXXXXX", temp_dir, prefix);
    if (_mktemp_s(path_out, path_size) != 0) {
        return -1;
    }
#else
    snprintf(path_out, path_size, "/tmp/%s_XXXXXX", prefix);
    int fd = mkstemp(path_out);
    if (fd < 0) {
        return -1;
    }
    close(fd);
#endif

    FILE *fp = fopen(path_out, "wb");
    if (!fp) {
        return -1;
    }

    size_t written = fwrite(data, 1, size, fp);
    fclose(fp);

    if (written != size) {
        remove(path_out);
        return -1;
    }

    return 0;
}

/* Read file contents into buffer */
static int read_file(const char *path, uint8_t *buffer, size_t buffer_size,
                     size_t *out_size) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return -1;
    }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (file_size < 0 || (size_t)file_size > buffer_size) {
        fclose(fp);
        return -1;
    }

    size_t read_bytes = fread(buffer, 1, file_size, fp);
    fclose(fp);

    if (read_bytes != (size_t)file_size) {
        return -1;
    }

    if (out_size) {
        *out_size = read_bytes;
    }

    return 0;
}

/* Execute external command */
static int execute_command(const char *command, const char *input_path,
                           const char *output_path) {
    /* Build full command line */
    size_t cmd_len = strlen(command) + strlen(input_path) + strlen(output_path) + 10;
    char *full_cmd = malloc(cmd_len);
    if (!full_cmd) {
        return -1;
    }

    snprintf(full_cmd, cmd_len, "%s \"%s\" \"%s\"", command, input_path, output_path);

    int result = system(full_cmd);
    free(full_cmd);

#ifdef _WIN32
    return result;
#else
    if (WIFEXITED(result)) {
        return WEXITSTATUS(result);
    }
    return -1;
#endif
}

static ncs_compress_error_t oodle_exec_init(void) {
    const char *command = ncs_compress_get_oodle_exec_command();
    if (!command) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }
    return NCS_COMPRESS_OK;
}

static void oodle_exec_cleanup(void) {
    /* Nothing to clean up */
}

static ncs_compress_algorithm_t oodle_exec_detect(const uint8_t *data, size_t size) {
    if (!data || size < 2) {
        return NCS_COMPRESS_UNKNOWN;
    }

    /* Same detection logic as native provider */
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

    return NCS_COMPRESS_OODLE_KRAKEN;
}

static ncs_compress_error_t oodle_exec_get_decompressed_size(
    const uint8_t *data, size_t size, size_t *out_size
) {
    (void)data;
    (void)size;
    (void)out_size;
    return NCS_COMPRESS_ERROR_UNSUPPORTED;
}

static ncs_compress_error_t oodle_exec_decompress(
    const uint8_t *src, size_t src_size,
    uint8_t *dst, size_t dst_size,
    size_t *out_size
) {
    const char *command = ncs_compress_get_oodle_exec_command();
    if (!command) {
        return NCS_COMPRESS_ERROR_NO_PROVIDER;
    }
    if (!src || src_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_INPUT;
    }
    if (!dst || dst_size == 0) {
        return NCS_COMPRESS_ERROR_INVALID_OUTPUT;
    }

    char input_path[512];
    char output_path[512];
    ncs_compress_error_t result = NCS_COMPRESS_ERROR_INTERNAL;

    /* Write compressed data to temp file */
    if (write_temp_file("ncs_in", src, src_size, input_path, sizeof(input_path)) != 0) {
        return NCS_COMPRESS_ERROR_INTERNAL;
    }

    /* Create output path */
    snprintf(output_path, sizeof(output_path), "%s.out", input_path);

    /* Execute decompression command */
    int exec_result = execute_command(command, input_path, output_path);
    if (exec_result != 0) {
        fprintf(stderr, "External decompression command failed with code %d\n", exec_result);
        result = NCS_COMPRESS_ERROR_EXEC_FAILED;
        goto cleanup;
    }

    /* Read decompressed data */
    size_t decompressed_size = 0;
    if (read_file(output_path, dst, dst_size, &decompressed_size) != 0) {
        result = NCS_COMPRESS_ERROR_INTERNAL;
        goto cleanup;
    }

    if (out_size) {
        *out_size = decompressed_size;
    }
    result = NCS_COMPRESS_OK;

cleanup:
    remove(input_path);
    remove(output_path);
    return result;
}

/* Provider definition */
const ncs_compress_provider_t ncs_compress_provider_oodle_exec = {
    .name = "oodle-exec",
    .supported_algorithms = (1 << NCS_COMPRESS_OODLE_KRAKEN) |
                           (1 << NCS_COMPRESS_OODLE_MERMAID) |
                           (1 << NCS_COMPRESS_OODLE_SELKIE) |
                           (1 << NCS_COMPRESS_OODLE_LEVIATHAN) |
                           (1 << NCS_COMPRESS_OODLE_HYDRA) |
                           (1 << NCS_COMPRESS_LZNA) |
                           (1 << NCS_COMPRESS_BITKNIT),
    .detect = oodle_exec_detect,
    .get_decompressed_size = oodle_exec_get_decompressed_size,
    .decompress = oodle_exec_decompress,
    .init = oodle_exec_init,
    .cleanup = oodle_exec_cleanup,
};
