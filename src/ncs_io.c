#include "ncs.h"
#include "ncs_compress.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Standard Oodle block size: 256KB */
#define OODLE_BLOCK_SIZE 262144

/* Read a big-endian 32-bit value */
static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

/* Find Oodle header in data.
 * Byte 0: low nibble 0x0C, high nibble selects algorithm.
 * Byte 1: bits 0-6 must match the expected decoder type for that algorithm. */
static const uint8_t *find_oodle_header(const uint8_t *data, size_t len) {
    static const uint8_t expected_decoder[16] = {
        [0x8] = 6,   /* Kraken */
        [0xA] = 10,  /* Selkie */
        [0xC] = 5,   /* Mermaid */
        [0xE] = 11,  /* Leviathan */
        /* Hydra (decoder type 12) exists but high nibble is unknown */
    };

    for (size_t i = 0; i + 1 < len; i++) {
        if ((data[i] & 0x0F) != 0x0C) continue;

        uint8_t high = data[i] >> 4;
        uint8_t expect = expected_decoder[high];
        if (expect && (data[i + 1] & 0x7F) == expect) {
            return data + i;
        }
    }
    return NULL;
}

/*
 * Check for files that have the compression flag set but aren't actually compressed.
 * These files have body_size >= uncompressed_size and are missing the internal
 * header signature (0x03 0x03 0x08 0x12 at offset 0x18).
 *
 * Structure: [NCS header 16B] [internal header] [uncompressed data]
 *
 * Returns 1 if handled (data extracted), 0 if not a false-compressed file, -1 on error.
 */
static int ncs_extract_uncompressed(ncs_file_t *ncs, uint32_t uncompressed_size,
                                     uint32_t body_size) {
    if (body_size < uncompressed_size || ncs->size < 0x1C) {
        return 0;
    }

    uint32_t internal_sig = *(uint32_t *)(ncs->data + 0x18);
    if (internal_sig == 0x12080303) {
        return 0;
    }

    size_t internal_hdr_size = body_size - uncompressed_size;
    size_t data_offset = 16 + internal_hdr_size;

    if (data_offset + uncompressed_size > ncs->size) {
        return -1;
    }

    uint8_t *extracted = malloc(uncompressed_size);
    if (!extracted) {
        return -1;
    }
    memcpy(extracted, ncs->data + data_offset, uncompressed_size);
    free(ncs->data);
    ncs->data = extracted;
    ncs->size = uncompressed_size;
    return 1;
}

/* Find the start of Oodle compressed data within the NCS body.
 * Returns pointer to the Oodle header, or NULL on error. */
static const uint8_t *find_oodle_start(const uint8_t *body_start, size_t body_len,
                                        uint8_t block_count) {
    size_t total_compressed = 0;
    for (int i = 0; i < block_count; i++) {
        total_compressed += read_be32(body_start + 0x40 + (i * 4));
    }

    size_t internal_header_size = body_len - total_compressed;
    if (internal_header_size >= body_len) {
        fprintf(stderr, "Error: Invalid internal header size\n");
        return NULL;
    }

    const uint8_t *oodle_start = body_start + internal_header_size;
    size_t remaining = body_len - internal_header_size;

    const uint8_t *verified = find_oodle_header(oodle_start, remaining);
    if (verified == oodle_start) {
        return oodle_start;
    }

    /* Calculated position didn't have a valid header, fall back to scanning */
    oodle_start = find_oodle_header(body_start, body_len);
    if (!oodle_start) {
        fprintf(stderr, "Error: Could not find Oodle header in compressed data\n");
    }
    return oodle_start;
}

/*
 * Check if file data is compressed and decompress if needed.
 * Returns 0 on success, -1 on error.
 *
 * On success, ncs->data may be replaced with decompressed data
 * and ncs->size updated accordingly.
 */
static int ncs_decompress_if_needed(ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->size < 16) {
        return 0;
    }

    uint32_t magic = *(uint32_t *)ncs->data;
    if ((magic & NCS_MAGIC_MASK) != NCS_MAGIC_VALUE) {
        return 0;
    }

    uint32_t flags = *(uint32_t *)(ncs->data + 4);
    if (flags == 0) {
        return 0;
    }

    uint32_t uncompressed_size = *(uint32_t *)(ncs->data + 8);
    uint32_t body_size = *(uint32_t *)(ncs->data + 12);

    if (uncompressed_size == 0 || body_size == 0) {
        return 0;
    }

    /* Check for false-compressed files (flag set but data is raw) */
    int extract_result = ncs_extract_uncompressed(ncs, uncompressed_size, body_size);
    if (extract_result != 0) {
        return (extract_result > 0) ? 0 : -1;
    }

    if (!ncs_compress_available()) {
        fprintf(stderr, "Error: File is compressed but no decompression provider available\n");
        fprintf(stderr, "Build with libooz support to decompress this file\n");
        fprintf(stderr, "Expected uncompressed size: %u bytes\n", uncompressed_size);
        return -1;
    }

    /*
     * NCS compressed files have an internal header between the NCS file header
     * and the actual Oodle compressed data. The internal header contains:
     * - Offset 0x0F (from body start): block count (1 byte)
     * - Offset 0x40 (from body start): block compressed sizes (4 bytes each, big-endian)
     */
    const uint8_t *body_start = ncs->data + 16;
    size_t body_len = ncs->size - 16;

    uint8_t block_count = 1;
    if (body_len > 0x10) {
        block_count = body_start[0x0F];
        if (block_count == 0) {
            block_count = 1;
        }
    }

    const uint8_t *oodle_start = find_oodle_start(body_start, body_len, block_count);
    if (!oodle_start) {
        return -1;
    }

    uint8_t *decompressed = malloc(uncompressed_size + 64);
    if (!decompressed) {
        fprintf(stderr, "Error: Failed to allocate decompression buffer\n");
        return -1;
    }

    size_t total_decompressed = 0;
    const uint8_t *block_ptr = oodle_start;

    for (int i = 0; i < block_count; i++) {
        uint32_t block_csize = read_be32(body_start + 0x40 + (i * 4));

        size_t expected_block_size = OODLE_BLOCK_SIZE;
        if (total_decompressed + expected_block_size > uncompressed_size) {
            expected_block_size = uncompressed_size - total_decompressed;
        }

        size_t out_size = 0;
        ncs_compress_error_t err = ncs_decompress(
            block_ptr, block_csize,
            decompressed + total_decompressed, expected_block_size,
            &out_size
        );

        if (err != NCS_COMPRESS_OK) {
            fprintf(stderr, "Error: Block %d decompression failed: %s\n",
                    i, ncs_compress_error_string(err));
            free(decompressed);
            return -1;
        }

        total_decompressed += out_size;
        block_ptr += block_csize;
    }

    if (total_decompressed != uncompressed_size) {
        fprintf(stderr, "Error: Decompressed size mismatch: got %zu, expected %u\n",
                total_decompressed, uncompressed_size);
        free(decompressed);
        return -1;
    }

    free(ncs->data);
    ncs->data = decompressed;
    ncs->size = total_decompressed;

    return 0;
}

ncs_file_t *ncs_load(const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror("Failed to open file");
        return NULL;
    }

    ncs_file_t *ncs = NULL;

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (file_size < 0) {
        perror("Failed to get file size");
        goto fail;
    }

    ncs = calloc(1, sizeof(ncs_file_t));
    if (!ncs) {
        perror("Failed to allocate NCS structure");
        goto fail;
    }

    ncs->data = malloc(file_size);
    if (!ncs->data) {
        perror("Failed to allocate file buffer");
        goto fail;
    }

    size_t bytes_read = fread(ncs->data, 1, file_size, fp);
    fclose(fp);
    fp = NULL;

    if (bytes_read != (size_t)file_size) {
        fprintf(stderr, "Failed to read entire file\n");
        goto fail;
    }

    ncs->size = file_size;

    if (ncs_decompress_if_needed(ncs) != 0) {
        goto fail;
    }

    return ncs;

fail:
    if (fp) fclose(fp);
    if (ncs) {
        free(ncs->data);
        free(ncs);
    }
    return NULL;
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
