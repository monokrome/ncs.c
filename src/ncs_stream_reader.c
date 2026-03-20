#include "ncs_stream.h"
#include "ncs_internal.h"
#include <string.h>

/* --- ncs_reader_t utilities --- */

int ncs_reader_read_exact(ncs_reader_t *reader, uint8_t *buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        int n = reader->read(reader->ctx, buf + total, len - total);
        if (n <= 0) return -1;
        total += (size_t)n;
    }
    return 0;
}

/* --- Memory reader --- */

static int mem_reader_read(void *ctx, uint8_t *buf, size_t len) {
    ncs_mem_reader_t *mr = ctx;
    size_t avail = mr->size - mr->pos;
    if (avail == 0) return 0;
    if (len > avail) len = avail;
    memcpy(buf, mr->data + mr->pos, len);
    mr->pos += len;
    return (int)len;
}

void ncs_mem_reader_init(ncs_mem_reader_t *mr, const uint8_t *data, size_t size) {
    mr->data = data;
    mr->size = size;
    mr->pos = 0;
}

ncs_reader_t ncs_reader_from_mem(ncs_mem_reader_t *mr) {
    return (ncs_reader_t){.ctx = mr, .read = mem_reader_read};
}

/* --- Streaming bit reader --- */

void ncs_stream_bit_reader_init(ncs_stream_bit_reader_t *sbr, ncs_reader_t reader) {
    memset(sbr, 0, sizeof(*sbr));
    sbr->reader = reader;
}

static int ensure_bytes(ncs_stream_bit_reader_t *sbr, size_t n) {
    size_t avail = sbr->buf_len - sbr->buf_pos;
    if (avail >= n) return 1;
    if (sbr->eof) return avail >= n;

    /* Compact: move unconsumed bytes to front */
    if (sbr->buf_pos > 0 && avail > 0) {
        memmove(sbr->buffer, sbr->buffer + sbr->buf_pos, avail);
    }
    sbr->bytes_consumed += sbr->buf_pos;
    sbr->buf_pos = 0;
    sbr->buf_len = avail;

    while (sbr->buf_len < NCS_STREAM_BUF_SIZE && !sbr->eof) {
        size_t space = NCS_STREAM_BUF_SIZE - sbr->buf_len;
        int got = sbr->reader.read(sbr->reader.ctx,
                                    sbr->buffer + sbr->buf_len, space);
        if (got <= 0) {
            sbr->eof = 1;
            break;
        }
        sbr->buf_len += (size_t)got;
        if (sbr->buf_len - sbr->buf_pos >= n) break;
    }

    return (sbr->buf_len - sbr->buf_pos) >= n;
}

uint32_t ncs_stream_bit_reader_read(ncs_stream_bit_reader_t *sbr, int n) {
    if (n <= 0 || n > 32) return 0;

    size_t bytes_needed = ((size_t)sbr->bit_pos + (size_t)n + 7) / 8;
    ensure_bytes(sbr, bytes_needed);

    uint32_t result = 0;
    int bits_read = 0;

    while (bits_read < n && sbr->buf_pos < sbr->buf_len) {
        int remaining_in_byte = 8 - sbr->bit_pos;
        int bits_to_read = remaining_in_byte < (n - bits_read) ?
                           remaining_in_byte : (n - bits_read);

        uint32_t mask = (1U << bits_to_read) - 1;
        uint8_t byte_val = sbr->buffer[sbr->buf_pos];
        uint32_t extracted = (byte_val >> sbr->bit_pos) & mask;

        result |= (extracted << bits_read);
        bits_read += bits_to_read;
        sbr->bit_pos += bits_to_read;

        if (sbr->bit_pos >= 8) {
            sbr->bit_pos = 0;
            sbr->buf_pos++;
        }
    }

    return result;
}

int ncs_stream_bit_reader_has_bits(ncs_stream_bit_reader_t *sbr, int n) {
    size_t bytes_needed = ((size_t)sbr->bit_pos + (size_t)n + 7) / 8;
    return ensure_bytes(sbr, bytes_needed);
}

size_t ncs_stream_bit_reader_tell(ncs_stream_bit_reader_t *sbr) {
    return sbr->bytes_consumed + sbr->buf_pos;
}

void ncs_stream_bit_reader_align(ncs_stream_bit_reader_t *sbr) {
    if (sbr->bit_pos != 0) {
        sbr->bit_pos = 0;
        sbr->buf_pos++;
    }
}

int ncs_stream_bit_reader_read_bit(ncs_stream_bit_reader_t *sbr) {
    return ncs_stream_bit_reader_read(sbr, 1) != 0;
}

uint32_t ncs_stream_bit_reader_read_index(ncs_stream_bit_reader_t *sbr, size_t table_size) {
    int bits = ncs_bits_required(table_size);
    return ncs_stream_bit_reader_read(sbr, bits);
}

/* --- Vtable adapter: slice bit reader --- */

static uint32_t slice_rif_read(void *ctx, int n) {
    return ncs_bit_reader_read(ctx, n);
}

static int slice_rif_has_bits(void *ctx, int n) {
    return ncs_bit_reader_has_bits(ctx, n);
}

static size_t slice_rif_tell(void *ctx) {
    return ncs_bit_reader_tell(ctx);
}

static void slice_rif_align(void *ctx) {
    ncs_bit_reader_align(ctx);
}

static int slice_rif_read_bit(void *ctx) {
    return ncs_bit_reader_read_bit(ctx);
}

static uint32_t slice_rif_read_index(void *ctx, size_t table_size) {
    return ncs_bit_reader_read_index(ctx, table_size);
}

ncs_bit_read_if_t ncs_bit_read_if_from_slice(ncs_bit_reader_t *reader) {
    return (ncs_bit_read_if_t){
        .ctx = reader,
        .read_bits = slice_rif_read,
        .has_bits = slice_rif_has_bits,
        .tell = slice_rif_tell,
        .align = slice_rif_align,
        .read_bit = slice_rif_read_bit,
        .read_index = slice_rif_read_index,
    };
}

/* --- Vtable adapter: streaming bit reader --- */

static uint32_t stream_rif_read(void *ctx, int n) {
    return ncs_stream_bit_reader_read(ctx, n);
}

static int stream_rif_has_bits(void *ctx, int n) {
    return ncs_stream_bit_reader_has_bits(ctx, n);
}

static size_t stream_rif_tell(void *ctx) {
    return ncs_stream_bit_reader_tell(ctx);
}

static void stream_rif_align(void *ctx) {
    ncs_stream_bit_reader_align(ctx);
}

static int stream_rif_read_bit(void *ctx) {
    return ncs_stream_bit_reader_read_bit(ctx);
}

static uint32_t stream_rif_read_index(void *ctx, size_t table_size) {
    return ncs_stream_bit_reader_read_index(ctx, table_size);
}

ncs_bit_read_if_t ncs_bit_read_if_from_stream(ncs_stream_bit_reader_t *sbr) {
    return (ncs_bit_read_if_t){
        .ctx = sbr,
        .read_bits = stream_rif_read,
        .has_bits = stream_rif_has_bits,
        .tell = stream_rif_tell,
        .align = stream_rif_align,
        .read_bit = stream_rif_read_bit,
        .read_index = stream_rif_read_index,
    };
}
