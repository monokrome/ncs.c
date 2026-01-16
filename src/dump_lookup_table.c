/* Dump lookup table contents to find patterns */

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

    printf("=== Lookup Table Dump ===\n");
    printf("Table entries: %zu\n", ncs->lookup_table.count);
    printf("String count: %zu\n\n", ncs->strings.count);

    printf("%-6s %-10s %-6s %s\n", "Index", "Value", "x578", "Interpretation");
    printf("%s\n", "--------------------------------------------------------------------------------");

    for (size_t i = 0; i < ncs->lookup_table.count; i++) {
        uint32_t value = ncs->lookup_table.entries[i];
        uint32_t mult_578 = i * 578;

        /* Check if value could be a string index */
        const char *as_string = "";
        if (value < ncs->strings.count && ncs->strings.strings[value]) {
            as_string = ncs->strings.strings[value];
            if (strlen(as_string) > 40) {
                as_string = "[long string]";
            }
        }

        printf("%-6zu 0x%08x %-6u", i, value, mult_578);

        if (value < ncs->strings.count) {
            printf(" str[%u]='%s'", value, as_string);
        }

        /* Special highlight for index 4 */
        if (i == 4) {
            printf("  <-- basetype should map here");
        }

        printf("\n");

        /* Show a few test formulas for index 4 */
        if (i == 4) {
            printf("       Formulas to test:\n");
            printf("         i * 578 = %zu (target: 2312)\n", i * 578);
            printf("         i * 578 + X = 2312, so X = %zu\n", 2312 - (i * 578));
        }
    }

    /* Search for 2312 in the table */
    printf("\nSearching for value 2312 (basetype string index):\n");
    for (size_t i = 0; i < ncs->lookup_table.count; i++) {
        if (ncs->lookup_table.entries[i] == 2312) {
            printf("  Found at table[%zu]\n", i);
        }
    }

    ncs_free(ncs);
    return 0;
}
