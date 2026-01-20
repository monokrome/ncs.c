#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int ncs_parse_header(ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->size < 32) {
        fprintf(stderr, "Invalid NCS file or too small\n");
        return -1;
    }

    uint8_t *data = ncs->data;

    /* Check for NCS container magic (compressed files) */
    uint32_t potential_magic = *(uint32_t *)(data + 0);

    if ((potential_magic & NCS_MAGIC_MASK) == NCS_MAGIC_VALUE) {
        /* This is a compressed NCS container file */
        ncs->header.magic = potential_magic;
        ncs->header.flags = *(uint32_t *)(data + 4);
        ncs->header.uncompressed_size = *(uint32_t *)(data + 8);
        ncs->header.body_size = *(uint32_t *)(data + 12);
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

        /* Skip container header, continue parsing from offset 16 */
        /* (Uncompressed container - payload follows directly) */
    } else {
        /* This is a raw decompressed payload (no NCS container header) */
        /* The first 16 bytes are part of the payload, not a container header */
        ncs->header.magic = 0;
        ncs->header.flags = 0;
        ncs->header.uncompressed_size = (uint32_t)ncs->size;
        ncs->header.body_size = (uint32_t)ncs->size;
        ncs->header.type_byte = 0;

        ncs_audit_record_parse(0, 0, NCS_CONFIDENCE_HIGH,
                              "raw_payload (no container header)");
    }

    /* Find type name (starts at offset 0x10 or 0x11) */
    size_t pos = 16;
    if (data[pos] == 0) pos++;  /* Skip null byte if present */

    ncs->header.type_offset = pos;

    /* Find end of type name */
    size_t type_end = pos;
    while (type_end < ncs->size && data[type_end] != 0) {
        type_end++;
    }

    size_t type_len = type_end - pos;
    ncs->header.type_name = malloc(type_len + 1);
    if (!ncs->header.type_name) {
        return -1;
    }
    memcpy(ncs->header.type_name, data + pos, type_len);
    ncs->header.type_name[type_len] = '\0';
    ncs_audit_record_parse(pos, type_len + 1, NCS_CONFIDENCE_HIGH, "type_name");

    /* For inv format, we have dependencies first, then format code */
    /* For itempoollist, format code comes right after type name */

    /* Skip dependencies for inv format */
    pos = type_end + 1;

    /* Search for known format codes directly */
    /* Format codes are lowercase letter sequences starting with "ab" */
    const char *known_formats[] = {
        /* Long codes first (greedy match) */
        "abcefhijlm", "abcefhijl", "abcefhij", "abcefijm", "abcefij", "abcefjm", "abceij",
        "abcehijl", "abchjlm", "abchjl",
        "abdhijlm",
        "abefhijlm", "abefhijl", "abefhij", "abefijlm", "abefijm", "abefijl", "abefij", "abefjm", "abefj", "abef",
        "abehjl", "abehijl", "abehij", "abehj",
        "abeijlm", "abeijm", "abeijl", "abeij", "abejl", "abej",
        "abfjm", "abfhijm", "abfhij", "abfijm", "abfij", "abfj",
        "abhjl", "abhijlm", "abhijl", "abhij", "abhj", "abh",
        "abijm", "abijlm", "abijl", "abij",
        "abjmpe", "abjlpe", "abjmp", "abjlp", "abjlm", "abjl", "abjx",
        NULL
    };

    for (size_t i = pos; i < ncs->size - 20 && i < pos + 600; i++) {
        for (int f = 0; known_formats[f] != NULL; f++) {
            size_t fmt_len = strlen(known_formats[f]);
            if (i + fmt_len < ncs->size &&
                memcmp(data + i, known_formats[f], fmt_len) == 0) {
                /* Verify next byte is null or non-lowercase (end of format) */
                uint8_t next_byte = data[i + fmt_len];
                if (next_byte == 0 || !islower(next_byte)) {
                    /* Found a format code */
                    ncs->header.format_offset = i;
                    ncs->header.format_code = malloc(fmt_len + 1);
                    if (!ncs->header.format_code) {
                        return -1;
                    }
                    memcpy(ncs->header.format_code, data + i, fmt_len);
                    ncs->header.format_code[fmt_len] = '\0';
                    ncs_audit_record_parse(i, fmt_len + 1, NCS_CONFIDENCE_HIGH, "format_code");
                    /* Skip format code and any following null */
                    pos = i + fmt_len;
                    if (data[pos] == 0) pos++;
                    goto format_found;
                }
            }
        }
    }
format_found:

    if (!ncs->header.format_code) {
        fprintf(stderr, "Failed to find format code\n");
        return -1;
    }

    /* Find string table start - look for readable ASCII sequences */
    /* Skip metadata section after format code (typically 20-40 bytes) */
    size_t search_start = pos;
    size_t search_limit = pos + 200;  /* Don't search too far */

    for (size_t i = search_start; i < search_limit && i < ncs->size - 20; i++) {
        /* Look for start of readable string */
        if (isalpha(data[i]) || data[i] == '/' || data[i] == '_') {
            /* Verify it's followed by more printable chars and then null */
            size_t check = i;
            int valid_chars = 0;

            while (check < ncs->size && check < i + 100) {
                if (data[check] == 0) {
                    /* Found null terminator */
                    if (valid_chars >= 2) {
                        /* This looks like a valid string start */
                        ncs->header.string_table_offset = i;
                        return 0;
                    }
                    break;
                }
                if (isprint(data[check])) {
                    valid_chars++;
                    check++;
                } else {
                    break;
                }
            }
        }
    }

    /* Fallback - if we didn't find it, use position after format code */
    if (ncs->header.string_table_offset == 0) {
        ncs->header.string_table_offset = pos;
    }

    return 0;
}

/* Check if a byte sequence looks like binary data (not a string) */
static int looks_like_binary(const uint8_t *data, size_t len) {
    if (len < 4) return 0;

    int non_ascii = 0;
    int control = 0;

    for (size_t i = 0; i < len && i < 32; i++) {
        if (data[i] < 32 && data[i] != 0) {
            control++;
        }
        if (data[i] > 127) {
            non_ascii++;
        }
    }

    /* If more than 30% non-ASCII or control chars, likely binary */
    return (non_ascii > len / 3) || (control > len / 4);
}

int ncs_parse_strings(ncs_file_t *ncs, size_t max_strings) {
    if (!ncs || !ncs->data) {
        return -1;
    }

    size_t pos = ncs->header.string_table_offset;
    if (pos == 0 || pos >= ncs->size) {
        fprintf(stderr, "Invalid string table offset\n");
        return -1;
    }

    /* Allocate arrays for strings and offsets */
    size_t capacity = max_strings > 0 ? max_strings : 1000;
    ncs->strings.strings = calloc(capacity, sizeof(char *));
    ncs->strings.offsets = calloc(capacity, sizeof(size_t));
    if (!ncs->strings.strings || !ncs->strings.offsets) {
        return -1;
    }

    size_t count = 0;
    uint8_t *data = ncs->data;
    int consecutive_binary = 0;

    while (pos < ncs->size && (max_strings == 0 || count < max_strings)) {
        /* Record offset */
        ncs->strings.offsets[count] = pos;

        /* Find null terminator */
        size_t start = pos;
        while (pos < ncs->size && data[pos] != 0) {
            pos++;
        }

        /* Get string length */
        size_t len = pos - start;

        /* If we have no max_strings, detect binary section */
        if (max_strings == 0 && len > 0) {
            if (looks_like_binary(data + start, len)) {
                consecutive_binary++;
                if (consecutive_binary > 3) {
                    /* Hit binary section */
                    break;
                }
            } else {
                consecutive_binary = 0;
            }
        }

        /* Copy string (even if empty) */
        ncs->strings.strings[count] = malloc(len + 1);
        if (!ncs->strings.strings[count]) {
            return -1;
        }

        if (len > 0) {
            memcpy(ncs->strings.strings[count], data + start, len);
        }
        ncs->strings.strings[count][len] = '\0';

        count++;

        /* Skip null terminator */
        if (pos < ncs->size) {
            pos++;
        }

        /* Reallocate if needed */
        if (max_strings == 0 && count >= capacity) {
            capacity *= 2;
            char **new_strings = realloc(ncs->strings.strings, capacity * sizeof(char *));
            size_t *new_offsets = realloc(ncs->strings.offsets, capacity * sizeof(size_t));
            if (!new_strings || !new_offsets) {
                return -1;
            }
            ncs->strings.strings = new_strings;
            ncs->strings.offsets = new_offsets;
        }
    }

    ncs->strings.count = count;
    ncs->header.binary_offset = pos;

    /* Record string table - HIGH confidence: fully extracted and understood as lookup table */
    size_t string_table_size = pos - ncs->header.string_table_offset;
    ncs_audit_record_parse(ncs->header.string_table_offset, string_table_size,
                          NCS_CONFIDENCE_HIGH, "string_table (lookup table for binary section)");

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
