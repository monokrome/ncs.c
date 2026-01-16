#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Correlate byte patterns with semantic meaning */

static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

static uint16_t read_u16_le(const uint8_t *data, size_t pos) {
    return (uint16_t)data[pos] | ((uint16_t)data[pos + 1] << 8);
}

/* Analyze what strings are referenced by each TAG_A pattern */
void correlate_tag_a_with_semantics(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== Correlating TAG_A bytes 1-4 with String Semantics ===\n\n");

    uint8_t *data = ncs->data;

    /* Group TAG_A instances by their bytes 1-4 value */
    typedef struct {
        uint32_t pattern;
        char **strings;
        size_t string_count;
        size_t capacity;
    } pattern_group_t;

    pattern_group_t *groups = malloc(sizeof(pattern_group_t) * 500);
    size_t group_count = 0;

    for (size_t i = 0; i < ncs->binary.tag_count && group_count < 500; i++) {
        if (ncs->binary.tags[i].type != TAG_A) continue;

        size_t pos = ncs->binary.tags[i].offset;
        if (pos + 6 >= ncs->size) continue;

        uint32_t pattern = read_u32_le(data, pos + 1);
        uint8_t str_idx = data[pos + 5];

        if (str_idx >= ncs->strings.count || !ncs->strings.strings[str_idx]) continue;

        /* Find or create group */
        pattern_group_t *group = NULL;
        for (size_t g = 0; g < group_count; g++) {
            if (groups[g].pattern == pattern) {
                group = &groups[g];
                break;
            }
        }

        if (!group && group_count < 500) {
            group = &groups[group_count++];
            group->pattern = pattern;
            group->capacity = 50;
            group->strings = malloc(sizeof(char*) * group->capacity);
            group->string_count = 0;
        }

        if (group && group->string_count < group->capacity) {
            /* Check if string already in group */
            int found = 0;
            for (size_t s = 0; s < group->string_count; s++) {
                if (strcmp(group->strings[s], ncs->strings.strings[str_idx]) == 0) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                group->strings[group->string_count++] = ncs->strings.strings[str_idx];
            }
        }
    }

    /* Sort groups by string count */
    for (size_t i = 0; i < group_count; i++) {
        for (size_t j = i + 1; j < group_count; j++) {
            if (groups[j].string_count > groups[i].string_count) {
                pattern_group_t temp = groups[i];
                groups[i] = groups[j];
                groups[j] = temp;
            }
        }
    }

    /* Analyze top patterns */
    printf("Top 10 TAG_A patterns by unique strings referenced:\n\n");

    for (size_t g = 0; g < group_count && g < 10; g++) {
        printf("Pattern 0x%08x: %zu unique strings\n", groups[g].pattern, groups[g].string_count);

        /* Show first 20 strings */
        printf("  Strings: ");
        for (size_t s = 0; s < groups[g].string_count && s < 20; s++) {
            printf("\"%s\"", groups[g].strings[s]);
            if (s < groups[g].string_count - 1 && s < 19) printf(", ");
        }
        if (groups[g].string_count > 20) {
            printf(" ... (%zu more)", groups[g].string_count - 20);
        }
        printf("\n\n");

        /* Look for semantic patterns */
        int has_part = 0, has_attr = 0, has_ui = 0, has_path = 0;
        for (size_t s = 0; s < groups[g].string_count; s++) {
            if (strstr(groups[g].strings[s], "part_")) has_part = 1;
            if (strstr(groups[g].strings[s], "attr_")) has_attr = 1;
            if (strstr(groups[g].strings[s], "uistat_")) has_ui = 1;
            if (strstr(groups[g].strings[s], "/Game/")) has_path = 1;
        }

        printf("  Semantic indicators: ");
        if (has_part) printf("[part names] ");
        if (has_attr) printf("[attributes] ");
        if (has_ui) printf("[UI stats] ");
        if (has_path) printf("[asset paths] ");
        printf("\n\n");
    }

    /* Cleanup */
    for (size_t g = 0; g < group_count; g++) {
        free(groups[g].strings);
    }
    free(groups);
}

/* Analyze TAG_F byte patterns more deeply */
void analyze_tag_f_bytes_deep(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== Deep TAG_F Byte Analysis ===\n\n");

    uint8_t *data = ncs->data;

    /* Check if specific byte ranges correlate with serial indices */
    printf("Testing correlation between byte positions and serial index:\n\n");

    typedef struct {
        uint32_t bytes_1_4[256];
        size_t count_1_4[256];
        uint32_t bytes_5_8[256];
        size_t count_5_8[256];
        size_t total;
    } serial_correlation_t;

    serial_correlation_t correlations[256] = {0};

    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        if (ncs->binary.tags[i].type != TAG_F) continue;

        size_t pos = ncs->binary.tags[i].offset;
        if (pos + 28 >= ncs->size) continue;

        uint8_t serial = data[pos + 27];
        uint32_t b1_4 = read_u32_le(data, pos + 1);
        uint32_t b5_8 = read_u32_le(data, pos + 5);

        if (correlations[serial].total < 256) {
            int found = 0;
            for (size_t c = 0; c < correlations[serial].total; c++) {
                if (correlations[serial].bytes_1_4[c] == b1_4) {
                    correlations[serial].count_1_4[c]++;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                correlations[serial].bytes_1_4[correlations[serial].total] = b1_4;
                correlations[serial].count_1_4[correlations[serial].total] = 1;
            }

            found = 0;
            for (size_t c = 0; c < correlations[serial].total; c++) {
                if (correlations[serial].bytes_5_8[c] == b5_8) {
                    correlations[serial].count_5_8[c]++;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                correlations[serial].bytes_5_8[correlations[serial].total] = b5_8;
                correlations[serial].count_5_8[correlations[serial].total] = 1;
                correlations[serial].total++;
            }
        }
    }

    /* Show patterns for serials with many instances */
    printf("Serial indices with most TAG_F instances:\n");

    for (int s = 0; s < 256; s++) {
        if (correlations[s].total > 5) {
            printf("\n  Serial %d: %zu unique byte patterns\n", s, correlations[s].total);

            /* Check if bytes 1-4 are constant for this serial */
            int unique_1_4 = 0;
            for (size_t c = 0; c < correlations[s].total; c++) {
                if (correlations[s].count_1_4[c] > 0) unique_1_4++;
            }

            if (unique_1_4 == 1) {
                printf("    Bytes [1-4]: CONSTANT = 0x%08x\n", correlations[s].bytes_1_4[0]);
            } else {
                printf("    Bytes [1-4]: %d unique values\n", unique_1_4);
            }
        }
    }
}

/* Look at context around TAG_F - what tags come before/after? */
void analyze_tag_f_context(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== TAG_F Context Analysis ===\n\n");
    printf("What tags appear before/after TAG_F?\n\n");

    typedef struct {
        ncs_tag_type_t before;
        ncs_tag_type_t after;
        size_t count;
    } context_pattern_t;

    context_pattern_t patterns[100] = {0};
    size_t pattern_count = 0;

    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        if (ncs->binary.tags[i].type != TAG_F) continue;

        ncs_tag_type_t before = (i > 0) ? ncs->binary.tags[i-1].type : 0;
        ncs_tag_type_t after = (i < ncs->binary.tag_count - 1) ? ncs->binary.tags[i+1].type : 0;

        /* Find or create pattern */
        int found = 0;
        for (size_t p = 0; p < pattern_count; p++) {
            if (patterns[p].before == before && patterns[p].after == after) {
                patterns[p].count++;
                found = 1;
                break;
            }
        }

        if (!found && pattern_count < 100) {
            patterns[pattern_count].before = before;
            patterns[pattern_count].after = after;
            patterns[pattern_count].count = 1;
            pattern_count++;
        }
    }

    /* Sort by count */
    for (size_t i = 0; i < pattern_count; i++) {
        for (size_t j = i + 1; j < pattern_count; j++) {
            if (patterns[j].count > patterns[i].count) {
                context_pattern_t temp = patterns[i];
                patterns[i] = patterns[j];
                patterns[j] = temp;
            }
        }
    }

    printf("Top context patterns:\n");
    for (size_t p = 0; p < pattern_count && p < 20; p++) {
        printf("  %s -> TAG_F -> %s: %zu occurrences\n",
               ncs_tag_name(patterns[p].before),
               ncs_tag_name(patterns[p].after),
               patterns[p].count);
    }
}

void ncs_correlate_patterns(const ncs_file_t *ncs) {
    if (!ncs) return;

    correlate_tag_a_with_semantics(ncs);
    analyze_tag_f_bytes_deep(ncs);
    analyze_tag_f_context(ncs);
}
