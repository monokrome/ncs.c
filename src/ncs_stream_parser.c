/* Streaming NCS parse pipeline */

#include "ncs_stream.h"
#include "ncs_internal.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static int string_table_grow(ncs_string_table_t *t, size_t *capacity) {
    size_t new_cap = *capacity * 2;
    char **new_strs = realloc(t->strings, new_cap * sizeof(char *));
    size_t *new_offs = realloc(t->offsets, new_cap * sizeof(size_t));
    if (!new_strs || !new_offs) return -1;
    t->strings = new_strs;
    t->offsets = new_offs;
    *capacity = new_cap;
    return 0;
}

static int string_table_add(ncs_string_table_t *t, size_t *count, size_t *capacity,
                             const uint8_t *data, size_t offset, size_t len) {
    if (*count >= *capacity && string_table_grow(t, capacity) < 0) return -1;

    char *s = malloc(len + 1);
    if (!s) return -1;
    if (len > 0) memcpy(s, data + offset, len);
    s[len] = '\0';

    t->strings[*count] = s;
    t->offsets[*count] = offset;
    (*count)++;
    return 0;
}

static int extract_strings(ncs_string_table_t *t, size_t *count, size_t *capacity,
                            const uint8_t *data, size_t len) {
    size_t pos = 0;
    while (pos < len) {
        size_t start = pos;
        while (pos < len && data[pos] != 0) pos++;
        if (string_table_add(t, count, capacity, data, start, pos - start) < 0) return -1;
        if (pos < len) pos++;
    }
    return 0;
}

static int parse_string_blocks(ncs_reader_t *reader, ncs_string_table_t *strings) {
    size_t capacity = 256;
    size_t count = 0;
    strings->strings = calloc(capacity, sizeof(char *));
    strings->offsets = calloc(capacity, sizeof(size_t));
    if (!strings->strings || !strings->offsets) return -1;

    for (int block = 0; block < 3; block++) {
        uint8_t block_hdr[16];
        if (ncs_reader_read_exact(reader, block_hdr, 16) < 0) break;

        uint32_t declared_count = ncs_read_u32_le(block_hdr);
        uint64_t byte_length = ncs_read_u64_le(block_hdr + 8);

        if (byte_length > 0) {
            uint8_t *block_data = malloc((size_t)byte_length);
            if (!block_data) return -1;

            if (ncs_reader_read_exact(reader, block_data, (size_t)byte_length) < 0) {
                free(block_data);
                return -1;
            }

            int rc = extract_strings(strings, &count, &capacity,
                                      block_data, (size_t)byte_length);
            free(block_data);
            if (rc < 0) return -1;
        }

        if (declared_count == 0 && byte_length == 0) break;
    }

    strings->count = count;
    return 0;
}

static int read_payload_header(ncs_reader_t *reader, uint32_t *out_string_bytes) {
    uint8_t phdr[16];
    if (ncs_reader_read_exact(reader, phdr, 16) < 0) return -1;

    uint32_t reserved = ncs_read_u32_le(phdr + 12);
    if (reserved != 0) return -1;

    *out_string_bytes = ncs_read_u32_le(phdr + 8);
    return 0;
}

static char *read_type_name(ncs_reader_t *reader, uint32_t string_bytes) {
    if (string_bytes == 0) return NULL;

    uint8_t *buf = malloc(string_bytes);
    if (!buf) return NULL;

    if (ncs_reader_read_exact(reader, buf, string_bytes) < 0) {
        free(buf);
        return NULL;
    }

    size_t len = 0;
    while (len < string_bytes && buf[len] != 0) len++;

    char *name = malloc(len + 1);
    if (name) {
        memcpy(name, buf, len);
        name[len] = '\0';
    }
    free(buf);
    return name;
}

static int skip_bit_matrix(ncs_reader_t *reader, uint8_t code_count, uint16_t index_count) {
    size_t matrix_bytes = ((size_t)index_count * code_count + 7) / 8;
    if (matrix_bytes == 0) return 0;

    uint8_t *skip = malloc(matrix_bytes);
    if (!skip) return -1;

    int rc = ncs_reader_read_exact(reader, skip, matrix_bytes);
    free(skip);
    return rc;
}

int ncs_stream_parse(ncs_reader_t *reader, ncs_stream_result_t *result) {
    if (!reader || !result) return -1;
    memset(result, 0, sizeof(*result));
    int rc = -1;

    uint32_t string_bytes;
    if (read_payload_header(reader, &string_bytes) < 0) goto fail;

    result->type_name = read_type_name(reader, string_bytes);

    /* Type code table header */
    uint8_t tct_hdr[3];
    if (ncs_reader_read_exact(reader, tct_hdr, 3) < 0) goto fail;

    uint8_t type_code_count = tct_hdr[0];
    uint16_t type_index_count = ncs_read_u16_le(tct_hdr + 1);
    if (type_code_count == 0 || type_code_count > 64) goto fail;

    /* Format codes */
    result->format_code = malloc(type_code_count + 1);
    if (!result->format_code) goto fail;
    if (ncs_reader_read_exact(reader, (uint8_t *)result->format_code, type_code_count) < 0) goto fail;
    result->format_code[type_code_count] = '\0';

    if (skip_bit_matrix(reader, type_code_count, type_index_count) < 0) goto fail;
    if (parse_string_blocks(reader, &result->strings) < 0) goto fail;

    /* Binary section: type table + records */
    ncs_stream_bit_reader_t sbr;
    ncs_stream_bit_reader_init(&sbr, *reader);
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_stream(&sbr);

    if (ncs_parse_type_table_impl(&rif, result->format_code, &result->data.types) < 0) goto fail;

    size_t capacity = 64;
    result->data.records = calloc(capacity, sizeof(ncs_record_t));
    if (!result->data.records) goto fail;
    result->data.count = 0;

    while (rif.has_bits(rif.ctx, 2)) {
        ncs_record_t record = {0};
        if (ncs_parse_record_impl(&rif, &result->strings, &result->data.types, &record) < 0) goto fail;

        if (record.count == 0) {
            free(record.entries);
            continue;
        }

        if (result->data.count >= capacity) {
            capacity *= 2;
            ncs_record_t *new_recs = realloc(result->data.records,
                                              capacity * sizeof(ncs_record_t));
            if (!new_recs) {
                ncs_free_record(&record);
                goto fail;
            }
            result->data.records = new_recs;
        }

        result->data.records[result->data.count++] = record;
    }

    rc = 0;
fail:
    if (rc < 0) ncs_stream_result_free(result);
    return rc;
}

void ncs_stream_result_free(ncs_stream_result_t *result) {
    if (!result) return;

    ncs_free_data(&result->data);

    if (result->strings.strings) {
        for (size_t i = 0; i < result->strings.count; i++) {
            free(result->strings.strings[i]);
        }
        free(result->strings.strings);
    }
    free(result->strings.offsets);
    result->strings.strings = NULL;
    result->strings.offsets = NULL;
    result->strings.count = 0;

    free(result->type_name);
    free(result->format_code);
    result->type_name = NULL;
    result->format_code = NULL;
}
