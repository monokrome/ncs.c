/* Debug tool to find table_index -> string_index mapping formula
 *
 * This program analyzes TAG_A field hashes and their relationship to
 * the lookup table and string table to discover the mapping formula.
 */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Read u32 little-endian */
static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

/* Search for a string in the string table */
static int find_string_index(const ncs_file_t *ncs, const char *needle) {
    for (size_t i = 0; i < ncs->strings.count; i++) {
        if (ncs->strings.strings[i] &&
            strcmp(ncs->strings.strings[i], needle) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <ncs-file> [known-field-name]\n", argv[0]);
        fprintf(stderr, "\nExamples:\n");
        fprintf(stderr, "  %s inv0.bin basetype\n", argv[0]);
        fprintf(stderr, "  %s inv0.bin\n", argv[0]);
        return 1;
    }

    const char *filename = argv[1];
    const char *search_field = (argc > 2) ? argv[2] : NULL;

    /* Load and parse NCS file */
    ncs_file_t *ncs = ncs_load(filename);
    if (!ncs) return 1;

    if (ncs_parse_header(ncs) != 0 ||
        ncs_parse_strings(ncs, 0) != 0 ||
        ncs_parse_binary(ncs) != 0) {
        fprintf(stderr, "Failed to parse NCS file\n");
        ncs_free(ncs);
        return 1;
    }

    printf("=== Lookup Table Mapping Analysis ===\n");
    printf("File: %s\n", filename);
    printf("Lookup table entries: %zu\n", ncs->lookup_table.count);
    printf("String table entries: %zu\n\n", ncs->strings.count);

    if (search_field) {
        /* Search mode: find specific field name */
        int str_idx = find_string_index(ncs, search_field);
        if (str_idx < 0) {
            printf("Field '%s' not found in string table\n", search_field);
            ncs_free(ncs);
            return 1;
        }

        printf("Found '%s' at string index %d\n\n", search_field, str_idx);
        printf("Now searching for TAG_A entries with this field name...\n\n");
    }

    /* Analyze all TAG_A entries */
    printf("TAG_A Analysis:\n");
    printf("%-8s %-10s %-10s %-6s %-5s %s\n",
           "Offset", "FieldHash", "LookupKey", "TblIdx", "StrIdx", "Value");
    printf("%s\n", "--------------------------------------------------------------------------------");

    int matches_found = 0;
    size_t pos = ncs->header.binary_offset;

    while (pos < ncs->size) {
        if (ncs->data[pos] == 0x61 && pos + 6 <= ncs->size) { /* TAG_A */
            uint32_t field_hash = read_u32_le(ncs->data, pos + 1);
            uint8_t str_idx = ncs->data[pos + 5];

            /* Look up in lookup table */
            size_t table_index;
            int found_in_table = ncs_lookup_field_hash(ncs, field_hash, &table_index);

            const char *value = "";
            if (str_idx < ncs->strings.count && ncs->strings.strings[str_idx]) {
                value = ncs->strings.strings[str_idx];
            }

            /* If searching for specific field, only show matches */
            if (search_field) {
                if (strcmp(value, search_field) == 0) {
                    printf("0x%06zx 0x%08x 0x%08x %-6zu %-5d %s\n",
                           pos, field_hash, field_hash >> 8,
                           found_in_table == 0 ? table_index : 9999,
                           str_idx, value);
                    matches_found++;
                }
            } else {
                /* Show all TAG_A entries (limit to first 50) */
                if (matches_found < 50) {
                    printf("0x%06zx 0x%08x 0x%08x %-6zu %-5d %s\n",
                           pos, field_hash, field_hash >> 8,
                           found_in_table == 0 ? table_index : 9999,
                           str_idx, value);
                }
                matches_found++;
            }
        }
        pos++;
    }

    if (search_field) {
        printf("\nFound %d TAG_A entries with field '%s'\n", matches_found, search_field);
    } else {
        printf("\nShowing first 50 of %d total TAG_A entries\n", matches_found);
    }

    /* If searching for specific field, show the pattern */
    if (search_field && matches_found > 0) {
        int str_idx = find_string_index(ncs, search_field);
        printf("\nAnalysis for '%s':\n", search_field);
        printf("  String index: %d\n", str_idx);
        printf("  Look for table_index values above and try to find formula:\n");
        printf("    table_index × ? + ? = %d\n", str_idx);
    }

    ncs_free(ncs);
    return 0;
}
