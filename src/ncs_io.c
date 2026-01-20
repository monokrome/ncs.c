#include "ncs.h"
#include "ncs_compress.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Check if file data is compressed and decompress if needed.
 * Returns 0 on success, -1 on error.
 *
 * On success, ncs->data may be replaced with decompressed data
 * and ncs->size updated accordingly.
 */
static int ncs_decompress_if_needed(ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->size < 16) {
        return 0;  /* Nothing to do */
    }

    /* Check for NCS magic */
    uint32_t magic = *(uint32_t *)ncs->data;
    if ((magic & NCS_MAGIC_MASK) != NCS_MAGIC_VALUE) {
        return 0;  /* Not an NCS container, nothing to decompress */
    }

    /* Check compression flags */
    uint32_t flags = *(uint32_t *)(ncs->data + 4);
    if (flags == 0) {
        return 0;  /* Not compressed */
    }

    /* Get expected uncompressed size */
    uint32_t uncompressed_size = *(uint32_t *)(ncs->data + 8);
    uint32_t body_size = *(uint32_t *)(ncs->data + 12);

    if (uncompressed_size == 0 || body_size == 0) {
        return 0;  /* Invalid sizes, skip decompression */
    }

    /* Check if compression support is available */
    if (!ncs_compress_available()) {
        fprintf(stderr, "Error: File is compressed but no decompression provider available\n");
        fprintf(stderr, "Build with libooz support to decompress this file\n");
        fprintf(stderr, "Expected uncompressed size: %u bytes\n", uncompressed_size);
        return -1;
    }

    /* Compressed data starts after the 16-byte header */
    const uint8_t *compressed_data = ncs->data + 16;
    size_t compressed_size = ncs->size - 16;

    /* Allocate buffer for decompressed data */
    uint8_t *decompressed = NULL;
    size_t decompressed_size = 0;

    ncs_compress_error_t err = ncs_decompress_alloc(
        compressed_data, compressed_size,
        uncompressed_size,
        &decompressed, &decompressed_size
    );

    if (err != NCS_COMPRESS_OK) {
        fprintf(stderr, "Error: Decompression failed: %s\n",
                ncs_compress_error_string(err));
        return -1;
    }

    /* Replace the file data with decompressed data */
    free(ncs->data);
    ncs->data = decompressed;
    ncs->size = decompressed_size;

    return 0;
}

ncs_file_t *ncs_load(const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror("Failed to open file");
        return NULL;
    }

    /* Get file size */
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (file_size < 0) {
        perror("Failed to get file size");
        fclose(fp);
        return NULL;
    }

    /* Allocate NCS structure */
    ncs_file_t *ncs = calloc(1, sizeof(ncs_file_t));
    if (!ncs) {
        perror("Failed to allocate NCS structure");
        fclose(fp);
        return NULL;
    }

    /* Allocate and read file data */
    ncs->data = malloc(file_size);
    if (!ncs->data) {
        perror("Failed to allocate file buffer");
        free(ncs);
        fclose(fp);
        return NULL;
    }

    size_t bytes_read = fread(ncs->data, 1, file_size, fp);
    fclose(fp);

    if (bytes_read != (size_t)file_size) {
        fprintf(stderr, "Failed to read entire file\n");
        free(ncs->data);
        free(ncs);
        return NULL;
    }

    ncs->size = file_size;

    /* Check for compression and decompress if needed */
    if (ncs_decompress_if_needed(ncs) != 0) {
        free(ncs->data);
        free(ncs);
        return NULL;
    }

    return ncs;
}

void ncs_free(ncs_file_t *ncs) {
    if (!ncs) return;

    if (ncs->data) free(ncs->data);
    if (ncs->header.type_name) free(ncs->header.type_name);
    if (ncs->header.format_code) free(ncs->header.format_code);
    if (ncs->header.metadata.data) free(ncs->header.metadata.data);

    /* Free dependencies */
    if (ncs->deps.deps) {
        for (size_t i = 0; i < ncs->deps.count; i++) {
            if (ncs->deps.deps[i]) free(ncs->deps.deps[i]);
        }
        free(ncs->deps.deps);
    }

    /* Free strings */
    if (ncs->strings.strings) {
        for (size_t i = 0; i < ncs->strings.count; i++) {
            if (ncs->strings.strings[i]) free(ncs->strings.strings[i]);
        }
        free(ncs->strings.strings);
    }
    if (ncs->strings.offsets) free(ncs->strings.offsets);

    /* Free lookup table */
    if (ncs->lookup_table.entries) free(ncs->lookup_table.entries);

    /* Free binary tags */
    if (ncs->binary.tags) free(ncs->binary.tags);

    free(ncs);
}

void ncs_print_hex(const uint8_t *data, size_t offset, size_t length) {
    for (size_t i = 0; i < length; i += 16) {
        printf("  %06zx: ", offset + i);

        /* Hex bytes */
        for (size_t j = 0; j < 16; j++) {
            if (i + j < length) {
                printf("%02x ", data[offset + i + j]);
            } else {
                printf("   ");
            }
        }

        printf(" |");

        /* ASCII representation */
        for (size_t j = 0; j < 16 && i + j < length; j++) {
            uint8_t byte = data[offset + i + j];
            printf("%c", (byte >= 32 && byte < 127) ? byte : '.');
        }

        printf("|\n");
    }
}
