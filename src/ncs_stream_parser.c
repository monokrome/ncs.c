/* Streaming NCS parse pipeline */

#include "ncs_stream.h"
#include "ncs_internal.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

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

            size_t pos = 0;
            while (pos < byte_length) {
                size_t start = pos;
                while (pos < byte_length && block_data[pos] != 0) pos++;
                size_t len = pos - start;

                if (count >= capacity) {
                    capacity *= 2;
                    char **new_strs = realloc(strings->strings, capacity * sizeof(char *));
                    size_t *new_offs = realloc(strings->offsets, capacity * sizeof(size_t));
                    if (!new_strs || !new_offs) {
                        free(block_data);
                        return -1;
                    }
                    strings->strings = new_strs;
                    strings->offsets = new_offs;
                }

                strings->strings[count] = malloc(len + 1);
                if (!strings->strings[count]) {
                    free(block_data);
                    return -1;
                }
                if (len > 0) memcpy(strings->strings[count], block_data + start, len);
                strings->strings[count][len] = '\0';
                strings->offsets[count] = start;
                count++;

                if (pos < byte_length) pos++;
            }
            free(block_data);
        }

        if (declared_count == 0 && byte_length == 0) break;
    }

    strings->count = count;
    return 0;
}

int ncs_stream_parse(ncs_reader_t *reader, ncs_stream_result_t *result) {
    if (!reader || !result) return -1;
    memset(result, 0, sizeof(*result));

    /* 1. Payload header (16 bytes) */
    uint8_t phdr[16];
    if (ncs_reader_read_exact(reader, phdr, 16) < 0) {
        fprintf(stderr, "stream_parse: failed to read payload header\n");
        return -1;
    }

    uint32_t string_bytes = ncs_read_u32_le(phdr + 8);
    uint32_t reserved = ncs_read_u32_le(phdr + 12);
    if (reserved != 0) {
        fprintf(stderr, "stream_parse: non-zero reserved field\n");
        return -1;
    }

    /* 2. Header strings */
    uint8_t *hdr_strings = NULL;
    if (string_bytes > 0) {
        hdr_strings = malloc(string_bytes);
        if (!hdr_strings) return -1;
        if (ncs_reader_read_exact(reader, hdr_strings, string_bytes) < 0) {
            free(hdr_strings);
            return -1;
        }
    }

    if (hdr_strings && string_bytes > 0) {
        size_t len = 0;
        while (len < string_bytes && hdr_strings[len] != 0) len++;
        result->type_name = malloc(len + 1);
        if (result->type_name) {
            memcpy(result->type_name, hdr_strings, len);
            result->type_name[len] = '\0';
        }
    }
    free(hdr_strings);

    /* 3. Type code table header (3 bytes) */
    uint8_t tct_hdr[3];
    if (ncs_reader_read_exact(reader, tct_hdr, 3) < 0) {
        fprintf(stderr, "stream_parse: failed to read type code table header\n");
        ncs_stream_result_free(result);
        return -1;
    }
    uint8_t type_code_count = tct_hdr[0];
    uint16_t type_index_count = ncs_read_u16_le(tct_hdr + 1);

    /* 4. Format codes */
    if (type_code_count == 0 || type_code_count > 64) {
        fprintf(stderr, "stream_parse: invalid type_code_count %u\n", type_code_count);
        ncs_stream_result_free(result);
        return -1;
    }

    result->format_code = malloc(type_code_count + 1);
    if (!result->format_code) {
        ncs_stream_result_free(result);
        return -1;
    }
    if (ncs_reader_read_exact(reader, (uint8_t *)result->format_code, type_code_count) < 0) {
        ncs_stream_result_free(result);
        return -1;
    }
    result->format_code[type_code_count] = '\0';

    /* 5. Skip bit matrix */
    size_t matrix_bits = (size_t)type_index_count * type_code_count;
    size_t matrix_bytes = (matrix_bits + 7) / 8;
    if (matrix_bytes > 0) {
        uint8_t *skip_buf = malloc(matrix_bytes);
        if (!skip_buf) {
            ncs_stream_result_free(result);
            return -1;
        }
        if (ncs_reader_read_exact(reader, skip_buf, matrix_bytes) < 0) {
            free(skip_buf);
            ncs_stream_result_free(result);
            return -1;
        }
        free(skip_buf);
    }

    /* 6. String blocks */
    if (parse_string_blocks(reader, &result->strings) < 0) {
        fprintf(stderr, "stream_parse: failed to parse string blocks\n");
        ncs_stream_result_free(result);
        return -1;
    }

    /* 7. Streaming bit reader for binary section */
    ncs_stream_bit_reader_t sbr;
    ncs_stream_bit_reader_init(&sbr, *reader);
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_stream(&sbr);

    /* 8. Type table */
    if (ncs_parse_type_table_impl(&rif, result->format_code, &result->data.types) < 0) {
        fprintf(stderr, "stream_parse: failed to parse type table\n");
        ncs_stream_result_free(result);
        return -1;
    }

    /* 9. Records */
    size_t capacity = 64;
    result->data.records = calloc(capacity, sizeof(ncs_record_t));
    if (!result->data.records) {
        ncs_stream_result_free(result);
        return -1;
    }
    result->data.count = 0;

    while (rif.has_bits(rif.ctx, 2)) {
        ncs_record_t record = {0};
        if (ncs_parse_record_impl(&rif, &result->strings, &result->data.types, &record) < 0) {
            ncs_stream_result_free(result);
            return -1;
        }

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
                ncs_stream_result_free(result);
                return -1;
            }
            result->data.records = new_recs;
        }

        result->data.records[result->data.count++] = record;
    }

    return 0;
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
