/* Verify the table_index × 578 = string_index formula */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <ncs-file>\n", argv[0]);
        return 1;
    }

    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) return 1;

    if (ncs_parse_header(ncs) != 0 ||
        ncs_parse_strings(ncs, 0) != 0 ||
        ncs_parse_binary(ncs) != 0) {
        fprintf(stderr, "Failed to parse NCS file\n");
        ncs_free(ncs);
        return 1;
    }

    printf("=== Formula Verification: string_index = table_index × 578 ===\n\n");
    printf("%-6s %-10s %-6s %-6s %s\n",
           "TblIdx", "LookupVal", "Calc", "Valid", "String at calculated index");
    printf("%s\n", "--------------------------------------------------------------------------------");

    int valid_count = 0;
    int total_count = 0;

    for (size_t i = 0; i < ncs->lookup_table.count && i < 20; i++) {
        uint32_t lookup_value = ncs->lookup_table.entries[i];
        size_t calculated_str_idx = i * 578;

        const char *str = "";
        int is_valid = 0;

        if (calculated_str_idx < ncs->strings.count &&
            ncs->strings.strings[calculated_str_idx]) {
            str = ncs->strings.strings[calculated_str_idx];
            is_valid = 1;
            valid_count++;
        }

        total_count++;

        printf("%-6zu 0x%08x %-6zu %-6s %s\n",
               i, lookup_value, calculated_str_idx,
               is_valid ? "YES" : "NO",
               str);
    }

    printf("\n%d/%d entries have valid strings at calculated index\n",
           valid_count, total_count);

    /* Now test with known field hashes */
    printf("\n=== Testing Known Field Hashes ===\n\n");

    struct {
        uint32_t hash;
        const char *expected_name;
    } known_fields[] = {
        {0x69035000, "basetype"},
        {0xb9035000, "TargetMode"},
        {0x9232bc00, "ItemType"},
        {0, NULL}
    };

    for (int i = 0; known_fields[i].expected_name; i++) {
        uint32_t hash = known_fields[i].hash;
        const char *expected = known_fields[i].expected_name;

        size_t table_idx;
        if (ncs_lookup_field_hash(ncs, hash, &table_idx) == 0) {
            size_t str_idx = table_idx * 578;
            const char *actual = "";

            if (str_idx < ncs->strings.count && ncs->strings.strings[str_idx]) {
                actual = ncs->strings.strings[str_idx];
            }

            int match = (strcmp(actual, expected) == 0);

            printf("Hash 0x%08x:\n", hash);
            printf("  Expected:   '%s'\n", expected);
            printf("  Table idx:  %zu\n", table_idx);
            printf("  String idx: %zu\n", str_idx);
            printf("  Actual:     '%s'\n", actual);
            printf("  Match:      %s\n\n", match ? "YES ✓" : "NO ✗");
        } else {
            printf("Hash 0x%08x: Not found in lookup table\n\n", hash);
        }
    }

    ncs_free(ncs);
    return 0;
}
