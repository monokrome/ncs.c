/* Streaming Oodle decompression reader - one block at a time */

#include "ncs_stream.h"
#include "ncs_compress.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define OODLE_BLOCK_SIZE 262144  /* 256KB */

static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static size_t block_expected_size(const ncs_decompress_reader_t *dr) {
    size_t remaining = dr->total_expected - dr->total_produced;
    return remaining < OODLE_BLOCK_SIZE ? remaining : OODLE_BLOCK_SIZE;
}

static int load_next_block(ncs_decompress_reader_t *dr) {
    if (dr->next_block >= dr->block_count) return 0;

    uint32_t csize = dr->block_csizes[dr->next_block];
    size_t dsize = block_expected_size(dr);

    size_t out_size = 0;
    ncs_compress_error_t err = ncs_decompress(
        dr->block_ptr, csize, dr->buffer, dsize, &out_size
    );
    if (err != NCS_COMPRESS_OK) {
        fprintf(stderr, "Streaming decompress block %zu failed: %s\n",
                dr->next_block, ncs_compress_error_string(err));
        return -1;
    }

    dr->buf_len = out_size;
    dr->buf_pos = 0;
    dr->total_produced += out_size;
    dr->block_ptr += csize;
    dr->next_block++;
    return 1;
}

static int decompress_reader_read(void *ctx, uint8_t *buf, size_t len) {
    ncs_decompress_reader_t *dr = ctx;

    size_t total = 0;
    while (total < len) {
        size_t avail = dr->buf_len - dr->buf_pos;
        if (avail == 0) {
            int rc = load_next_block(dr);
            if (rc < 0) return -1;
            if (rc == 0) break;
            continue;
        }

        size_t chunk = len - total;
        if (chunk > avail) chunk = avail;
        memcpy(buf + total, dr->buffer + dr->buf_pos, chunk);
        dr->buf_pos += chunk;
        total += chunk;
    }

    return total > 0 ? (int)total : 0;
}

/* Find the Oodle header byte pattern */
static const uint8_t *find_oodle_header(const uint8_t *data, size_t len) {
    static const uint8_t expected_decoder[16] = {
        [0x8] = 6,   /* Kraken */
        [0xA] = 10,  /* Selkie */
        [0xC] = 5,   /* Mermaid */
        [0xE] = 11,  /* Leviathan */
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

static int parse_block_sizes(const uint8_t *body, size_t body_len,
                             uint32_t **out_sizes, size_t *out_count) {
    uint8_t count = 1;
    if (body_len > 0x10) {
        count = body[0x0F];
        if (count == 0) count = 1;
    }

    uint32_t *sizes = calloc(count, sizeof(uint32_t));
    if (!sizes) return -1;

    for (size_t i = 0; i < count; i++) {
        if (0x40 + (i + 1) * 4 > body_len) {
            free(sizes);
            return -1;
        }
        sizes[i] = read_be32(body + 0x40 + i * 4);
    }

    *out_sizes = sizes;
    *out_count = count;
    return 0;
}

static const uint8_t *find_oodle_start(const uint8_t *body, size_t body_len,
                                        const uint32_t *block_csizes, size_t block_count) {
    size_t total_compressed = 0;
    for (size_t i = 0; i < block_count; i++) {
        total_compressed += block_csizes[i];
    }

    if (total_compressed >= body_len) return NULL;

    size_t header_size = body_len - total_compressed;
    const uint8_t *candidate = body + header_size;
    const uint8_t *verified = find_oodle_header(candidate, body_len - header_size);

    if (verified == candidate) return verified;

    return find_oodle_header(body, body_len);
}

int ncs_decompress_reader_init(ncs_decompress_reader_t *dr,
                                const uint8_t *body, size_t body_len,
                                size_t expected_decompressed) {
    if (!dr || !body || body_len < 0x41) return -1;

    memset(dr, 0, sizeof(*dr));
    dr->total_expected = expected_decompressed;

    if (parse_block_sizes(body, body_len, &dr->block_csizes, &dr->block_count) < 0) {
        return -1;
    }

    const uint8_t *start = find_oodle_start(body, body_len,
                                             dr->block_csizes, dr->block_count);
    if (!start) {
        fprintf(stderr, "Streaming decompress: no Oodle header found\n");
        ncs_decompress_reader_free(dr);
        return -1;
    }

    dr->block_ptr = start;
    dr->buffer = malloc(OODLE_BLOCK_SIZE);
    if (!dr->buffer) {
        ncs_decompress_reader_free(dr);
        return -1;
    }

    return 0;
}

void ncs_decompress_reader_free(ncs_decompress_reader_t *dr) {
    if (!dr) return;
    free(dr->block_csizes);
    free(dr->buffer);
    memset(dr, 0, sizeof(*dr));
}

ncs_reader_t ncs_reader_from_decompress(ncs_decompress_reader_t *dr) {
    return (ncs_reader_t){.ctx = dr, .read = decompress_reader_read};
}
