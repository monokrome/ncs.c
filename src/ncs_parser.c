#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Read little-endian integers (safe for unaligned access) */
static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t read_u64_le(const uint8_t *p) {
    return (uint64_t)read_u32_le(p) | ((uint64_t)read_u32_le(p + 4) << 32);
}

int ncs_parse_header(ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->size < 32) {
        fprintf(stderr, "Invalid NCS file or too small\n");
        return -1;
    }

    uint8_t *data = ncs->data;

    /* Check for NCS container magic (compressed files) */
    uint32_t potential_magic = read_u32_le(data);

    if ((potential_magic & NCS_MAGIC_MASK) == NCS_MAGIC_VALUE) {
        ncs->header.magic = potential_magic;
        ncs->header.flags = read_u32_le(data + 4);
        ncs->header.uncompressed_size = read_u32_le(data + 8);
        ncs->header.body_size = read_u32_le(data + 12);
        ncs->header.type_byte = ncs->header.magic & 0xFF;

        if (ncs->header.flags != 0) {
            fprintf(stderr, "Compressed NCS container (flags=0x%08x)\n",
                    ncs->header.flags);
            fprintf(stderr, "Decompress the file first before parsing\n");
            fprintf(stderr, "Expected uncompressed size: %u bytes\n",
                    ncs->header.uncompressed_size);
            return -1;
        }

        ncs_audit_record_parse(0, 16, NCS_CONFIDENCE_HIGH,
                              "ncs_container_header (magic, flags, sizes)");

        /* Payload header follows container header */
        ncs->header.payload_offset = 16;
    } else {
        /* Raw decompressed payload (no container header) */
        ncs->header.magic = 0;
        ncs->header.flags = 0;
        ncs->header.uncompressed_size = (uint32_t)ncs->size;
        ncs->header.body_size = (uint32_t)ncs->size;
        ncs->header.type_byte = 0;
        ncs->header.payload_offset = 0;

        ncs_audit_record_parse(0, 0, NCS_CONFIDENCE_HIGH,
                              "raw_payload (no container header)");
    }

    /* Parse payload header (BlobHeader): entry_count, flags, string_bytes, reserved */
    size_t po = ncs->header.payload_offset;
    if (po + 16 > ncs->size) {
        fprintf(stderr, "File too small for payload header\n");
        return -1;
    }

    ncs->header.payload.entry_count = read_u32_le(data + po);
    ncs->header.payload.flags = read_u32_le(data + po + 4);
    ncs->header.payload.string_bytes = read_u32_le(data + po + 8);
    ncs->header.payload.reserved = read_u32_le(data + po + 12);

    ncs_audit_record_parse(po, 16, NCS_CONFIDENCE_HIGH,
                          "payload_header (entry_count, flags, string_bytes, reserved)");

    if (ncs->header.payload.reserved != 0) {
        fprintf(stderr, "Invalid payload header: reserved field is non-zero\n");
        return -1;
    }

    if (ncs->header.payload.entry_count > 100000) {
        fprintf(stderr, "Invalid payload header: entry_count too large (%u)\n",
                ncs->header.payload.entry_count);
        return -1;
    }

    /* Header strings region: [po+16 .. po+16+string_bytes] */
    size_t hdr_strings_start = po + 16;
    size_t hdr_strings_end = hdr_strings_start + ncs->header.payload.string_bytes;

    if (hdr_strings_end > ncs->size) {
        fprintf(stderr, "Invalid payload header: string_bytes extends past file\n");
        return -1;
    }

    /* Body starts after header strings */
    ncs->header.body_offset = hdr_strings_end;

    /* Extract type name (first null-terminated header string) */
    size_t type_start = hdr_strings_start;
    size_t type_end = type_start;
    while (type_end < hdr_strings_end && data[type_end] != 0) {
        type_end++;
    }

    size_t type_len = type_end - type_start;
    ncs->header.type_name = malloc(type_len + 1);
    if (!ncs->header.type_name) {
        return -1;
    }
    memcpy(ncs->header.type_name, data + type_start, type_len);
    ncs->header.type_name[type_len] = '\0';
    ncs->header.type_offset = type_start;
    ncs_audit_record_parse(type_start, type_len + 1, NCS_CONFIDENCE_HIGH, "type_name");

    /* Extract format code from body's type code table */
    size_t body = ncs->header.body_offset;
    if (body + 3 > ncs->size) {
        fprintf(stderr, "File too small for type code table\n");
        return -1;
    }

    uint8_t type_code_count = data[body];
    /* type_index_count is at body+1..body+2 (read during string parsing) */

    if (type_code_count == 0 || type_code_count > 64) {
        fprintf(stderr, "Invalid type_code_count: %u\n", type_code_count);
        return -1;
    }

    size_t fmt_offset = body + 3;
    if (fmt_offset + type_code_count > ncs->size) {
        fprintf(stderr, "Type codes extend past file\n");
        return -1;
    }

    ncs->header.format_offset = fmt_offset;
    ncs->header.format_code = malloc(type_code_count + 1);
    if (!ncs->header.format_code) {
        return -1;
    }
    memcpy(ncs->header.format_code, data + fmt_offset, type_code_count);
    ncs->header.format_code[type_code_count] = '\0';
    ncs_audit_record_parse(fmt_offset, type_code_count, NCS_CONFIDENCE_HIGH, "format_code");

    return 0;
}

/* Parse null-terminated strings from a region into the string table */
static int parse_strings_from_region(
    ncs_file_t *ncs, const uint8_t *data,
    size_t region_start, size_t region_end,
    size_t *count, size_t *capacity, size_t max_strings
) {
    size_t pos = region_start;

    while (pos < region_end && (max_strings == 0 || *count < max_strings)) {
        size_t start = pos;
        while (pos < region_end && data[pos] != 0) {
            pos++;
        }

        size_t len = pos - start;

        /* Grow arrays if needed */
        if (*count >= *capacity) {
            size_t new_capacity = *capacity * 2;
            char **new_strings = realloc(ncs->strings.strings, new_capacity * sizeof(char *));
            if (!new_strings) {
                ncs->strings.count = *count;
                return -1;
            }
            ncs->strings.strings = new_strings;

            size_t *new_offsets = realloc(ncs->strings.offsets, new_capacity * sizeof(size_t));
            if (!new_offsets) {
                ncs->strings.count = *count;
                return -1;
            }
            ncs->strings.offsets = new_offsets;
            *capacity = new_capacity;
        }

        ncs->strings.offsets[*count] = start;
        ncs->strings.strings[*count] = malloc(len + 1);
        if (!ncs->strings.strings[*count]) {
            return -1;
        }
        if (len > 0) {
            memcpy(ncs->strings.strings[*count], data + start, len);
        }
        ncs->strings.strings[*count][len] = '\0';
        (*count)++;

        /* Skip null terminator */
        if (pos < region_end) {
            pos++;
        }
    }

    return 0;
}

int ncs_parse_strings(ncs_file_t *ncs, size_t max_strings) {
    if (!ncs || !ncs->data) {
        return -1;
    }

    uint8_t *data = ncs->data;
    size_t body = ncs->header.body_offset;

    if (body + 3 > ncs->size) {
        fprintf(stderr, "Body offset past end of file\n");
        return -1;
    }

    /* Read type code table header from body */
    uint8_t type_code_count = data[body];
    uint16_t type_index_count = read_u16_le(data + body + 1);
    size_t pos = body + 3 + type_code_count;

    /* Skip bit matrix (type_index_count rows * type_code_count columns, byte-aligned) */
    size_t matrix_bits = (size_t)type_index_count * type_code_count;
    size_t matrix_bytes = (matrix_bits + 7) / 8;
    pos += matrix_bytes;

    if (pos > ncs->size) {
        fprintf(stderr, "Bit matrix extends past end of file\n");
        return -1;
    }

    ncs->header.string_table_offset = pos;

    /* Allocate string arrays */
    size_t capacity = max_strings > 0 ? max_strings : 1000;
    ncs->strings.strings = calloc(capacity, sizeof(char *));
    ncs->strings.offsets = calloc(capacity, sizeof(size_t));
    if (!ncs->strings.strings || !ncs->strings.offsets) {
        return -1;
    }

    size_t count = 0;

    /* Read up to 3 string blocks, each with:
     *   declared_count (u32) + flags (u32) + byte_length (u64) = 16-byte header
     *   followed by byte_length bytes of null-terminated strings */
    for (int block = 0; block < 3; block++) {
        if (pos + 16 > ncs->size) {
            break;
        }

        uint32_t declared_count = read_u32_le(data + pos);
        /* uint32_t block_flags = read_u32_le(data + pos + 4); */
        uint64_t byte_length = read_u64_le(data + pos + 8);
        pos += 16;

        /* Validate byte_length */
        if (byte_length > ncs->size - pos) {
            fprintf(stderr, "String block %d byte_length extends past file\n", block);
            break;
        }

        size_t block_end = pos + (size_t)byte_length;

        ncs_audit_record_parse(pos - 16, 16 + (size_t)byte_length,
                              NCS_CONFIDENCE_HIGH,
                              block == 0 ? "string_block_values" :
                              block == 1 ? "string_block_kinds" :
                                           "string_block_keys");

        if (parse_strings_from_region(ncs, data, pos, block_end,
                                      &count, &capacity, max_strings) < 0) {
            return -1;
        }

        pos = block_end;

        /* If declared_count is 0, no more blocks follow */
        if (declared_count == 0 && byte_length == 0) {
            break;
        }
    }

    ncs->strings.count = count;
    ncs->header.binary_offset = pos;

    size_t string_table_size = pos - ncs->header.string_table_offset;
    ncs_audit_record_parse(ncs->header.string_table_offset, string_table_size,
                          NCS_CONFIDENCE_HIGH, "string_table (structured blocks)");

    return 0;
}

void ncs_print_header(const ncs_file_t *ncs) {
    if (!ncs) return;

    printf("=== NCS File Header ===\n");
    printf("File size: %zu bytes (0x%zx)\n", ncs->size, ncs->size);

    printf("\nFile header (16 bytes):\n");
    printf("  Magic:             0x%08x", ncs->header.magic);
    if ((ncs->header.magic & NCS_MAGIC_MASK) == NCS_MAGIC_VALUE) {
        printf(" (valid NCS, type_byte=0x%02x)\n", ncs->header.type_byte);
    } else {
        printf(" (INVALID)\n");
    }
    printf("  Flags:             0x%08x", ncs->header.flags);
    if (ncs->header.flags == 0) {
        printf(" (uncompressed)\n");
    } else {
        printf(" (compressed)\n");
    }
    printf("  Uncompressed size: %u bytes\n", ncs->header.uncompressed_size);
    printf("  Body size:         %u bytes\n", ncs->header.body_size);

    printf("\nType name: '%s' (offset 0x%zx)\n",
           ncs->header.type_name ? ncs->header.type_name : "(null)",
           ncs->header.type_offset);

    if (ncs->header.format_code) {
        printf("Format code: '%s' (offset 0x%zx)\n",
               ncs->header.format_code, ncs->header.format_offset);
    }

    printf("String table offset: 0x%zx\n", ncs->header.string_table_offset);
    printf("Binary section offset: 0x%zx\n", ncs->header.binary_offset);

    if (ncs->header.binary_offset > 0) {
        size_t binary_size = ncs->size - ncs->header.binary_offset;
        printf("Binary section size: %zu bytes\n", binary_size);
    }
}

void ncs_print_strings(const ncs_file_t *ncs, int show_all) {
    if (!ncs || !ncs->strings.strings) return;

    printf("\n=== String Table ===\n");
    printf("String count: %zu\n\n", ncs->strings.count);

    size_t limit = show_all ? ncs->strings.count : 20;

    if (!show_all && ncs->strings.count > 40) {
        /* Show first 20 */
        printf("First 20 strings:\n");
        for (size_t i = 0; i < 20 && i < ncs->strings.count; i++) {
            const char *str = ncs->strings.strings[i];
            size_t len = strlen(str);
            if (len == 0) {
                printf("  [%5zu] @0x%06zx: (empty)\n",
                       i, ncs->strings.offsets[i]);
            } else if (len > 60) {
                printf("  [%5zu] @0x%06zx: %.57s...\n",
                       i, ncs->strings.offsets[i], str);
            } else {
                printf("  [%5zu] @0x%06zx: %s\n",
                       i, ncs->strings.offsets[i], str);
            }
        }

        /* Show last 20 */
        printf("\nLast 20 strings:\n");
        size_t start = ncs->strings.count > 20 ? ncs->strings.count - 20 : 0;
        for (size_t i = start; i < ncs->strings.count; i++) {
            const char *str = ncs->strings.strings[i];
            size_t len = strlen(str);
            if (len == 0) {
                printf("  [%5zu] @0x%06zx: (empty)\n",
                       i, ncs->strings.offsets[i]);
            } else if (len > 60) {
                printf("  [%5zu] @0x%06zx: %.57s...\n",
                       i, ncs->strings.offsets[i], str);
            } else {
                printf("  [%5zu] @0x%06zx: %s\n",
                       i, ncs->strings.offsets[i], str);
            }
        }
    } else {
        /* Show all strings */
        for (size_t i = 0; i < limit && i < ncs->strings.count; i++) {
            const char *str = ncs->strings.strings[i];
            size_t len = strlen(str);
            if (len == 0) {
                printf("  [%5zu] @0x%06zx: (empty)\n",
                       i, ncs->strings.offsets[i]);
            } else if (len > 60) {
                printf("  [%5zu] @0x%06zx: %.57s...\n",
                       i, ncs->strings.offsets[i], str);
            } else {
                printf("  [%5zu] @0x%06zx: %s\n",
                       i, ncs->strings.offsets[i], str);
            }
        }
    }
}
