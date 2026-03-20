#ifndef NCS_STREAM_H
#define NCS_STREAM_H

#include "ncs.h"
#include <stdint.h>
#include <stddef.h>

#define NCS_STREAM_BUF_SIZE 8192

/*
 * Abstract byte reader.
 * read() should return bytes read (>0), 0 on EOF, or -1 on error.
 */
typedef struct {
    void *ctx;
    int (*read)(void *ctx, uint8_t *buf, size_t len);
} ncs_reader_t;

/* Read exactly len bytes. Returns 0 on success, -1 on error/short read. */
int ncs_reader_read_exact(ncs_reader_t *reader, uint8_t *buf, size_t len);

/* Memory buffer reader */
typedef struct {
    const uint8_t *data;
    size_t size;
    size_t pos;
} ncs_mem_reader_t;

void ncs_mem_reader_init(ncs_mem_reader_t *mr, const uint8_t *data, size_t size);
ncs_reader_t ncs_reader_from_mem(ncs_mem_reader_t *mr);

/* Streaming bit reader with internal buffering */
typedef struct {
    ncs_reader_t reader;
    uint8_t buffer[NCS_STREAM_BUF_SIZE];
    size_t buf_len;
    size_t buf_pos;
    int bit_pos;
    size_t bytes_consumed;
    int eof;
} ncs_stream_bit_reader_t;

void ncs_stream_bit_reader_init(ncs_stream_bit_reader_t *sbr, ncs_reader_t reader);
uint32_t ncs_stream_bit_reader_read(ncs_stream_bit_reader_t *sbr, int n);
int ncs_stream_bit_reader_has_bits(ncs_stream_bit_reader_t *sbr, int n);
size_t ncs_stream_bit_reader_tell(ncs_stream_bit_reader_t *sbr);
void ncs_stream_bit_reader_align(ncs_stream_bit_reader_t *sbr);
int ncs_stream_bit_reader_read_bit(ncs_stream_bit_reader_t *sbr);
uint32_t ncs_stream_bit_reader_read_index(ncs_stream_bit_reader_t *sbr, size_t table_size);

/*
 * Abstract bit reader interface (vtable).
 * Allows decode functions to work with both slice and stream readers.
 */
typedef struct {
    void *ctx;
    uint32_t (*read_bits)(void *ctx, int n);
    int (*has_bits)(void *ctx, int n);
    size_t (*tell)(void *ctx);
    void (*align)(void *ctx);
    int (*read_bit)(void *ctx);
    uint32_t (*read_index)(void *ctx, size_t table_size);
} ncs_bit_read_if_t;

ncs_bit_read_if_t ncs_bit_read_if_from_slice(ncs_bit_reader_t *reader);
ncs_bit_read_if_t ncs_bit_read_if_from_stream(ncs_stream_bit_reader_t *sbr);

/*
 * Streaming Oodle decompression reader.
 * Decompresses one block (~256KB) at a time.
 */
typedef struct {
    const uint8_t *block_ptr;
    uint32_t *block_csizes;
    size_t block_count;
    size_t next_block;
    uint8_t *buffer;
    size_t buf_len;
    size_t buf_pos;
    size_t total_expected;
    size_t total_produced;
} ncs_decompress_reader_t;

/*
 * Initialize from NCS body data (after 16-byte file header).
 * Returns 0 on success, -1 on error.
 */
int ncs_decompress_reader_init(ncs_decompress_reader_t *dr,
                                const uint8_t *body, size_t body_len,
                                size_t expected_decompressed);
void ncs_decompress_reader_free(ncs_decompress_reader_t *dr);
ncs_reader_t ncs_reader_from_decompress(ncs_decompress_reader_t *dr);

/* Streaming parse result */
typedef struct {
    ncs_data_t data;
    ncs_string_table_t strings;
    char *type_name;
    char *format_code;
} ncs_stream_result_t;

/*
 * Parse NCS data from decompressed payload via streaming.
 * The reader must provide the decompressed NCS payload
 * (starting from the payload header).
 * Returns 0 on success, -1 on error.
 */
int ncs_stream_parse(ncs_reader_t *reader, ncs_stream_result_t *result);

/* Free streaming parse result */
void ncs_stream_result_free(ncs_stream_result_t *result);

#endif /* NCS_STREAM_H */
