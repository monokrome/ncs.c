/* Analyze different formula variants to find patterns across file types */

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

    printf("=== Formula Variant Analysis ===\n");
    printf("File: %s\n", argv[1]);
    printf("Type: %s\n", ncs->header.type_name);
    printf("Lookup table: %zu entries\n", ncs->lookup_table.count);
    printf("String table: %zu entries\n\n", ncs->strings.count);

    if (ncs->lookup_table.count == 0) {
        printf("No lookup table found in this file.\n");
        ncs_free(ncs);
        return 0;
    }

    /* Try different multipliers */
    int multipliers[] = {1, 2, 4, 8, 16, 23, 24, 25, 32, 50, 100, 289, 578, 1156, 0};

    printf("Testing different formulas (showing first 10 table entries):\n\n");

    for (int m = 0; multipliers[m] != 0; m++) {
        int multiplier = multipliers[m];
        int valid_count = 0;
        int test_limit = (ncs->lookup_table.count < 10) ? ncs->lookup_table.count : 10;

        for (size_t i = 0; i < test_limit; i++) {
            size_t calc_idx = i * multiplier;
            if (calc_idx < ncs->strings.count &&
                ncs->strings.strings[calc_idx] &&
                ncs->strings.strings[calc_idx][0] != '\0' &&
                strlen(ncs->strings.strings[calc_idx]) > 0) {
                valid_count++;
            }
        }

        printf("Multiplier %4d: %d/%d valid strings\n", multiplier, valid_count, test_limit);

        /* Show details for high-scoring multipliers */
        if (valid_count >= test_limit / 2) {
            printf("  Examples:\n");
            for (size_t i = 0; i < 5 && i < test_limit; i++) {
                size_t calc_idx = i * multiplier;
                const char *str = "";
                if (calc_idx < ncs->strings.count && ncs->strings.strings[calc_idx]) {
                    str = ncs->strings.strings[calc_idx];
                    if (strlen(str) > 50) str = "[long string]";
                }
                printf("    table[%zu] × %d = string[%zu] = '%s'\n", i, multiplier, calc_idx, str);
            }
        }
    }

    /* Try to find the optimal multiplier by testing all entries */
    printf("\n=== Finding Optimal Multiplier ===\n");
    int best_multiplier = 0;
    int best_score = 0;

    for (int mult = 1; mult <= 2000; mult++) {
        int score = 0;
        for (size_t i = 0; i < ncs->lookup_table.count && i < 50; i++) {
            size_t calc_idx = i * mult;
            if (calc_idx < ncs->strings.count &&
                ncs->strings.strings[calc_idx] &&
                ncs->strings.strings[calc_idx][0] != '\0' &&
                strlen(ncs->strings.strings[calc_idx]) > 2) {
                score++;
            }
        }

        if (score > best_score) {
            best_score = score;
            best_multiplier = mult;
        }
    }

    size_t test_count = (ncs->lookup_table.count < 50) ? ncs->lookup_table.count : 50;
    printf("Best multiplier: %d (score: %d/%zu)\n", best_multiplier, best_score, test_count);
    printf("\nExamples with multiplier %d:\n", best_multiplier);
    for (size_t i = 0; i < 10 && i < ncs->lookup_table.count; i++) {
        size_t calc_idx = i * best_multiplier;
        const char *str = "";
        if (calc_idx < ncs->strings.count && ncs->strings.strings[calc_idx]) {
            str = ncs->strings.strings[calc_idx];
            if (strlen(str) > 60) str = "[long string]";
        }
        printf("  table[%zu] × %d = string[%zu] = '%s'\n", i, best_multiplier, calc_idx, str);
    }

    ncs_free(ncs);
    return 0;
}
