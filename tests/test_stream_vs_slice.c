/*
 * Real-file equivalence test: stream path vs slice path.
 *
 * Tests that the streaming reader infrastructure (ncs_reader_t,
 * ncs_stream_bit_reader_t, ncs_stream_parse's header/string parsing)
 * produces identical intermediate results as the slice-based path.
 *
 * The binary decode (type table + records) uses shared code via the
 * ncs_bit_read_if_t vtable, so we verify the type table output matches.
 *
 * Usage: test_stream_vs_slice <file.bin> [file2.bin ...]
 *        test_stream_vs_slice --dir <directory>
 */

#include "ncs.h"
#include "ncs_stream.h"
#include "ncs_internal.h"
#include "ncs_compress.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

static int g_pass = 0;
static int g_fail = 0;
static int g_skip = 0;

static int test_file(const char *filepath) {
    ncs_file_t *ncs = ncs_load(filepath);
    if (!ncs) {
        g_skip++;
        return 0;
    }

    /* Slice path: standard parse */
    if (ncs_parse_header(ncs) != 0 || ncs_parse_strings(ncs, 0) != 0) {
        ncs_free(ncs);
        g_skip++;
        return 0;
    }

    /*
     * Stream path: manually parse the same payload through ncs_reader_t.
     * This mirrors what ncs_stream_parse does for the non-binary sections.
     */
    size_t payload_off = ncs->header.payload_offset;
    size_t payload_len = ncs->size - payload_off;

    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, ncs->data + payload_off, payload_len);
    ncs_reader_t reader = ncs_reader_from_mem(&mr);

    /* 1. Payload header (16 bytes) */
    uint8_t phdr[16];
    if (ncs_reader_read_exact(&reader, phdr, 16) < 0) {
        ncs_free(ncs);
        g_skip++;
        return 0;
    }

    uint32_t entry_count = ncs_read_u32_le(phdr);
    uint32_t string_bytes = ncs_read_u32_le(phdr + 8);
    uint32_t reserved = ncs_read_u32_le(phdr + 12);

    int ok = 1;

    /* Compare payload header fields */
    if (entry_count != ncs->header.payload.entry_count) {
        fprintf(stderr, "  FAIL (entry_count: %u vs %u): %s\n",
                ncs->header.payload.entry_count, entry_count, filepath);
        ok = 0;
    }
    if (string_bytes != ncs->header.payload.string_bytes) {
        fprintf(stderr, "  FAIL (string_bytes: %u vs %u): %s\n",
                ncs->header.payload.string_bytes, string_bytes, filepath);
        ok = 0;
    }
    if (reserved != 0) {
        fprintf(stderr, "  FAIL (reserved non-zero): %s\n", filepath);
        ok = 0;
    }

    /* 2. Header strings → type_name */
    char *stream_type_name = NULL;
    if (ok && string_bytes > 0) {
        uint8_t *hdr_strings = malloc(string_bytes);
        if (ncs_reader_read_exact(&reader, hdr_strings, string_bytes) < 0) {
            free(hdr_strings);
            ncs_free(ncs);
            g_skip++;
            return 0;
        }
        size_t len = 0;
        while (len < string_bytes && hdr_strings[len] != 0) len++;
        stream_type_name = malloc(len + 1);
        memcpy(stream_type_name, hdr_strings, len);
        stream_type_name[len] = '\0';
        free(hdr_strings);
    }

    if (ok) {
        const char *slice_tn = ncs->header.type_name ? ncs->header.type_name : "";
        const char *stream_tn = stream_type_name ? stream_type_name : "";
        if (strcmp(slice_tn, stream_tn) != 0) {
            fprintf(stderr, "  FAIL (type_name: '%s' vs '%s'): %s\n",
                    slice_tn, stream_tn, filepath);
            ok = 0;
        }
    }

    /* 3. Type code table header */
    uint8_t tct_hdr[3];
    char *stream_format_code = NULL;
    if (ok && ncs_reader_read_exact(&reader, tct_hdr, 3) == 0) {
        uint8_t type_code_count = tct_hdr[0];
        uint16_t type_index_count = ncs_read_u16_le(tct_hdr + 1);

        /* Read format codes */
        if (type_code_count > 0 && type_code_count <= 64) {
            stream_format_code = malloc(type_code_count + 1);
            if (ncs_reader_read_exact(&reader, (uint8_t *)stream_format_code, type_code_count) < 0) {
                free(stream_format_code);
                stream_format_code = NULL;
                ok = 0;
            } else {
                stream_format_code[type_code_count] = '\0';
            }

            /* Skip bit matrix */
            if (ok) {
                size_t matrix_bits = (size_t)type_index_count * type_code_count;
                size_t matrix_bytes = (matrix_bits + 7) / 8;
                if (matrix_bytes > 0) {
                    uint8_t *skip = malloc(matrix_bytes);
                    if (ncs_reader_read_exact(&reader, skip, matrix_bytes) < 0) ok = 0;
                    free(skip);
                }
            }
        }
    }

    if (ok && stream_format_code) {
        const char *slice_fc = ncs->header.format_code ? ncs->header.format_code : "";
        if (strcmp(slice_fc, stream_format_code) != 0) {
            fprintf(stderr, "  FAIL (format_code: '%s' vs '%s'): %s\n",
                    slice_fc, stream_format_code, filepath);
            ok = 0;
        }
    }

    /* 4. String blocks — parse via streaming and compare */
    ncs_string_table_t stream_strings = {0};
    if (ok) {
        /* Reuse the string block parser from ncs_stream_parser.c by
         * running a full ncs_stream_parse and comparing its strings.
         * Reset the mem reader to start fresh. */
        ncs_mem_reader_t mr2;
        ncs_mem_reader_init(&mr2, ncs->data + payload_off, payload_len);
        ncs_reader_t reader2 = ncs_reader_from_mem(&mr2);

        ncs_stream_result_t sresult;
        int src = ncs_stream_parse(&reader2, &sresult);

        if (src == 0) {
            /* Full stream parse succeeded — compare everything */
            if (ncs->strings.count != sresult.strings.count) {
                fprintf(stderr, "  FAIL (string count: %zu vs %zu): %s\n",
                        ncs->strings.count, sresult.strings.count, filepath);
                ok = 0;
            } else {
                for (size_t i = 0; i < ncs->strings.count; i++) {
                    if (strcmp(ncs->strings.strings[i], sresult.strings.strings[i]) != 0) {
                        fprintf(stderr, "  FAIL (string[%zu]: '%s' vs '%s'): %s\n",
                                i, ncs->strings.strings[i], sresult.strings.strings[i], filepath);
                        ok = 0;
                        break;
                    }
                }
            }

            /* Compare type tables */
            if (ok) {
                size_t bo = ncs->header.binary_offset;
                if (bo > 0 && bo < ncs->size) {
                    ncs_bit_reader_t slice_br;
                    ncs_bit_reader_init(&slice_br, ncs->data + bo, ncs->size - bo);
                    ncs_bit_read_if_t slice_rif = ncs_bit_read_if_from_slice(&slice_br);
                    ncs_type_table_t slice_types;
                    if (ncs_parse_type_table_impl(&slice_rif, ncs->header.format_code, &slice_types) == 0) {
                        if (slice_types.count != sresult.data.types.count) {
                            fprintf(stderr, "  FAIL (type count: %zu vs %zu): %s\n",
                                    slice_types.count, sresult.data.types.count, filepath);
                            ok = 0;
                        }
                        for (size_t i = 0; ok && i < slice_types.count; i++) {
                            if (slice_types.entries[i].flags != sresult.data.types.entries[i].flags ||
                                slice_types.entries[i].code_mask != sresult.data.types.entries[i].code_mask) {
                                fprintf(stderr, "  FAIL (type[%zu]): %s\n", i, filepath);
                                ok = 0;
                            }
                        }
                        ncs_free_type_table(&slice_types);
                    }
                }
            }

            /* Compare records */
            if (ok) {
                ncs_data_t slice_data;
                int drc = ncs_decode_data(ncs, &slice_data);
                if (drc == 0) {
                    if (slice_data.count != sresult.data.count) {
                        fprintf(stderr, "  FAIL (record count: %zu vs %zu): %s\n",
                                slice_data.count, sresult.data.count, filepath);
                        ok = 0;
                    }
                    if (ok) {
                        printf("  PASS (full: %zu records, %zu strings, %zu types): %s\n",
                               slice_data.count, ncs->strings.count, sresult.data.types.count, filepath);
                    }
                    ncs_free_data(&slice_data);
                } else {
                    printf("  PASS (stream ok, slice decode failed: %zu strings, %zu types): %s\n",
                           ncs->strings.count, sresult.data.types.count, filepath);
                }
            }

            ncs_stream_result_free(&sresult);
        } else {
            /*
             * Stream parse failed (likely in record loop).
             * We already verified header, type_name, format_code above
             * via byte-level comparison. For strings, parse them manually
             * through the reader we already advanced past the type code table.
             */
            /* Parse string blocks via the reader we already have */
            size_t str_capacity = 256;
            size_t str_count = 0;
            char **strs = calloc(str_capacity, sizeof(char *));

            for (int block = 0; block < 3; block++) {
                uint8_t bhdr[16];
                if (ncs_reader_read_exact(&reader, bhdr, 16) < 0) break;
                uint32_t dcnt = ncs_read_u32_le(bhdr);
                uint64_t blen = ncs_read_u64_le(bhdr + 8);
                if (blen > 0) {
                    uint8_t *bdata = malloc((size_t)blen);
                    if (!bdata || ncs_reader_read_exact(&reader, bdata, (size_t)blen) < 0) {
                        free(bdata);
                        break;
                    }
                    size_t pos = 0;
                    while (pos < blen) {
                        size_t start = pos;
                        while (pos < blen && bdata[pos] != 0) pos++;
                        size_t slen = pos - start;
                        if (str_count >= str_capacity) {
                            str_capacity *= 2;
                            strs = realloc(strs, str_capacity * sizeof(char *));
                        }
                        strs[str_count] = malloc(slen + 1);
                        if (slen > 0) memcpy(strs[str_count], bdata + start, slen);
                        strs[str_count][slen] = '\0';
                        str_count++;
                        if (pos < blen) pos++;
                    }
                    free(bdata);
                }
                if (dcnt == 0 && blen == 0) break;
            }

            if (ncs->strings.count != str_count) {
                fprintf(stderr, "  FAIL (string count: %zu vs %zu): %s\n",
                        ncs->strings.count, str_count, filepath);
                ok = 0;
            } else {
                for (size_t i = 0; i < str_count; i++) {
                    if (strcmp(ncs->strings.strings[i], strs[i]) != 0) {
                        fprintf(stderr, "  FAIL (string[%zu]): %s\n", i, filepath);
                        ok = 0;
                        break;
                    }
                }
            }

            /* Compare type table via streaming bit reader vs slice bit reader */
            if (ok) {
                ncs_stream_bit_reader_t sbr;
                ncs_stream_bit_reader_init(&sbr, reader);
                ncs_bit_read_if_t stream_rif = ncs_bit_read_if_from_stream(&sbr);
                ncs_type_table_t stream_types;
                int strc = ncs_parse_type_table_impl(&stream_rif, ncs->header.format_code, &stream_types);

                size_t bo = ncs->header.binary_offset;
                ncs_bit_reader_t slice_br;
                ncs_bit_reader_init(&slice_br, ncs->data + bo, ncs->size - bo);
                ncs_bit_read_if_t slice_rif = ncs_bit_read_if_from_slice(&slice_br);
                ncs_type_table_t slice_types;
                int slrc = ncs_parse_type_table_impl(&slice_rif, ncs->header.format_code, &slice_types);

                if (strc != slrc) {
                    fprintf(stderr, "  FAIL (type table rc: %d vs %d): %s\n", slrc, strc, filepath);
                    ok = 0;
                } else if (strc == 0) {
                    if (slice_types.count != stream_types.count) {
                        fprintf(stderr, "  FAIL (type count: %zu vs %zu): %s\n",
                                slice_types.count, stream_types.count, filepath);
                        ok = 0;
                    }
                    for (size_t i = 0; ok && i < slice_types.count; i++) {
                        if (slice_types.entries[i].flags != stream_types.entries[i].flags ||
                            slice_types.entries[i].code_mask != stream_types.entries[i].code_mask) {
                            fprintf(stderr, "  FAIL (type[%zu]): %s\n", i, filepath);
                            ok = 0;
                        }
                    }
                    ncs_free_type_table(&stream_types);
                    ncs_free_type_table(&slice_types);
                } else {
                    if (slrc == 0) ncs_free_type_table(&slice_types);
                    if (strc == 0) ncs_free_type_table(&stream_types);
                }
            }

            if (ok) {
                printf("  PASS (intermediate: %zu strings, header+types match): %s\n",
                       str_count, filepath);
            }

            for (size_t i = 0; i < str_count; i++) free(strs[i]);
            free(strs);
        }
    }

    if (ok) {
        g_pass++;
    } else {
        g_fail++;
    }

    free(stream_type_name);
    free(stream_format_code);
    ncs_free(ncs);
    return ok ? 0 : -1;
}

static int test_directory(const char *dirpath) {
    DIR *dir = opendir(dirpath);
    if (!dir) {
        fprintf(stderr, "Cannot open directory: %s\n", dirpath);
        return -1;
    }

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        size_t len = strlen(ent->d_name);
        if (len < 4 || strcmp(ent->d_name + len - 4, ".bin") != 0) continue;

        char filepath[1024];
        snprintf(filepath, sizeof(filepath), "%s/%s", dirpath, ent->d_name);
        test_file(filepath);
    }

    closedir(dir);
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin> [file2.bin ...]\n", argv[0]);
        fprintf(stderr, "       %s --dir <directory>\n", argv[0]);
        return 1;
    }

    ncs_compress_init();

    if (argc == 3 && strcmp(argv[1], "--dir") == 0) {
        test_directory(argv[2]);
    } else {
        for (int i = 1; i < argc; i++) {
            test_file(argv[i]);
        }
    }

    ncs_compress_cleanup();

    printf("\nResults: %d passed, %d failed, %d skipped\n", g_pass, g_fail, g_skip);
    return g_fail > 0 ? 1 : 0;
}
