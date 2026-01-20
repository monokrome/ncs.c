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

/* Find Oodle header in data */
static const uint8_t *find_oodle_header(const uint8_t *data, size_t len) {
    for (size_t i = 0; i + 1 < len; i++) {
        uint8_t b0 = data[i];
        uint8_t b1 = data[i + 1];
        /*
         * Valid Oodle header format:
         * - Byte 0: compression type (0x8C=Kraken, 0xAC=Selkie, 0xCC=Mermaid, 0xEC=Leviathan)
         * - Byte 1: decoder type (bits 0-6), must match compression type:
         *   - Kraken (0x8x): decoder type 6
         *   - Mermaid (0xCx): decoder type 5
         *   - Selkie (0xAx): decoder type 10
         *   - Leviathan (0xEx): decoder type 11
         *   - Hydra: decoder type 12
         */
        if ((b0 & 0x0F) == 0x0C) {
            uint8_t high_nibble = b0 >> 4;
            uint8_t decoder_type = b1 & 0x7F;

            int valid = 0;
            switch (high_nibble) {
                case 0x8:  /* Kraken */
                    valid = (decoder_type == 6);
                    break;
                case 0xC:  /* Mermaid */
                    valid = (decoder_type == 5);
                    break;
                case 0xA:  /* Selkie */
                    valid = (decoder_type == 10);
                    break;
                case 0xE:  /* Leviathan */
                    valid = (decoder_type == 11);
                    break;
            }

            if (valid) {
                return data + i;
            }
        }
    }
    return NULL;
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

    /*
     * Check for files that have the compression flag set but aren't actually compressed.
     * These files have:
     * - body_size >= uncompressed_size (compressed data is normally smaller)
     * - Missing the internal header signature (0x03 0x03 0x08 0x12 at offset 0x18)
     *
     * Structure: [NCS header 16B] [internal header] [uncompressed data]
     * internal_header_size = body_size - uncompressed_size
     * data starts at: 16 + internal_header_size
     */
    if (body_size >= uncompressed_size && ncs->size >= 0x1C) {
        uint32_t internal_sig = *(uint32_t *)(ncs->data + 0x18);
        if (internal_sig != 0x12080303) {  /* Little-endian check for 03 03 08 12 */
            size_t internal_hdr_size = body_size - uncompressed_size;
            size_t data_offset = 16 + internal_hdr_size;

            if (data_offset + uncompressed_size > ncs->size) {
                return -1;  /* Invalid sizes */
            }

            /* Extract the actual uncompressed data */
            uint8_t *extracted = malloc(uncompressed_size);
            if (!extracted) {
                return -1;
            }
            memcpy(extracted, ncs->data + data_offset, uncompressed_size);
            free(ncs->data);
            ncs->data = extracted;
            ncs->size = uncompressed_size;
            return 0;
        }
    }

    /* Check if compression support is available */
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
     *
     * We scan for the Oodle header pattern:
     * - First byte: (byte & 0x0F) == 0x0C (Oodle magic)
     * - Second byte: decoder_type in {5, 6, 10, 11, 12}
     */
    const uint8_t *body_start = ncs->data + 16;
    size_t body_len = ncs->size - 16;

    /* Get block count from internal header */
    uint8_t block_count = 1;
    if (body_len > 0x10) {
        block_count = body_start[0x0F];
        if (block_count == 0) {
            block_count = 1;
        }
    }

    /*
     * Calculate total compressed size from block sizes to find where Oodle data starts.
     * Block sizes are at offset 0x40 from body start, 4 bytes each, big-endian.
     */
    size_t total_compressed = 0;
    for (int i = 0; i < block_count; i++) {
        total_compressed += read_be32(body_start + 0x40 + (i * 4));
    }

    /* Internal header size = body length - total compressed data */
    size_t internal_header_size = body_len - total_compressed;
    if (internal_header_size >= body_len) {
        fprintf(stderr, "Error: Invalid internal header size\n");
        return -1;
    }

    /* Oodle data starts after the internal header */
    const uint8_t *oodle_start = body_start + internal_header_size;

    /* Verify this looks like an Oodle header */
    const uint8_t *verified_header = find_oodle_header(oodle_start, body_len - internal_header_size);
    if (!verified_header || verified_header != oodle_start) {
        /* If calculated position doesn't have a valid header, fall back to scanning */
        oodle_start = find_oodle_header(body_start, body_len);
        if (!oodle_start) {
            fprintf(stderr, "Error: Could not find Oodle header in compressed data\n");
            return -1;
        }
    }

    /* Allocate buffer for decompressed data */
    uint8_t *decompressed = malloc(uncompressed_size + 64);
    if (!decompressed) {
        fprintf(stderr, "Error: Failed to allocate decompression buffer\n");
        return -1;
    }

    size_t total_decompressed = 0;
    const uint8_t *block_ptr = oodle_start;

    if (block_count == 1) {
        /* Single block: use block size from header */
        size_t compressed_size = read_be32(body_start + 0x40);
        size_t out_size = 0;

        ncs_compress_error_t err = ncs_decompress(
            block_ptr, compressed_size,
            decompressed, uncompressed_size,
            &out_size
        );

        if (err != NCS_COMPRESS_OK) {
            fprintf(stderr, "Error: Decompression failed: %s\n",
                    ncs_compress_error_string(err));
            free(decompressed);
            return -1;
        }
        total_decompressed = out_size;
    } else {
        /* Multi-block: decompress each block separately */
        /* Block compressed sizes are at offset 0x40 from body start (big-endian) */
        for (int i = 0; i < block_count; i++) {
            /* Read compressed size for this block */
            uint32_t block_csize = read_be32(body_start + 0x40 + (i * 4));

            /* Calculate expected decompressed size for this block */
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
    }

    if (total_decompressed != uncompressed_size) {
        fprintf(stderr, "Error: Decompressed size mismatch: got %zu, expected %u\n",
                total_decompressed, uncompressed_size);
        free(decompressed);
        return -1;
    }

    /* Replace the file data with decompressed data */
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
