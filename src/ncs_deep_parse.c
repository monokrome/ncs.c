#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Deep analysis - figure out what each byte actually means */

typedef struct {
    uint8_t tag_byte;
    uint32_t data1;  /* bytes 1-4 */
    uint16_t data2;  /* bytes 5-6 or just byte 5 */
    /* More fields as we discover them */
} tag_common_t;

/* Read u32 little-endian */
static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

/* Read u16 little-endian */
static uint16_t read_u16_le(const uint8_t *data, size_t pos) {
    return (uint16_t)data[pos] | ((uint16_t)data[pos + 1] << 8);
}

/* Analyze TAG_A patterns - what are bytes 1-4? */
void analyze_tag_a_patterns(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->binary.tag_count == 0) return;

    printf("\n=== Deep Analysis: TAG_A Structure ===\n");
    printf("Analyzing all TAG_A instances to understand bytes 1-4...\n\n");

    uint8_t *data = ncs->data;
    size_t tag_a_count = 0;

    /* Collect all TAG_A instances */
    typedef struct {
        size_t offset;
        uint32_t bytes_1_4;
        uint8_t byte_5;
        uint16_t bytes_5_6;
        char *string_value;
    } tag_a_instance_t;

    tag_a_instance_t *instances = malloc(sizeof(tag_a_instance_t) * 1000);
    size_t instance_count = 0;

    for (size_t i = 0; i < ncs->binary.tag_count && instance_count < 1000; i++) {
        if (ncs->binary.tags[i].type != TAG_A) continue;

        size_t pos = ncs->binary.tags[i].offset;
        if (pos + 6 >= ncs->size) continue;

        uint32_t bytes_1_4 = read_u32_le(data, pos + 1);
        uint8_t byte_5 = data[pos + 5];
        uint16_t bytes_5_6 = read_u16_le(data, pos + 5);

        instances[instance_count].offset = pos;
        instances[instance_count].bytes_1_4 = bytes_1_4;
        instances[instance_count].byte_5 = byte_5;
        instances[instance_count].bytes_5_6 = bytes_5_6;

        /* Get string if valid index */
        if (byte_5 < ncs->strings.count && ncs->strings.strings[byte_5]) {
            instances[instance_count].string_value = ncs->strings.strings[byte_5];
        } else if (bytes_5_6 < ncs->strings.count && ncs->strings.strings[bytes_5_6]) {
            instances[instance_count].string_value = ncs->strings.strings[bytes_5_6];
        } else {
            instances[instance_count].string_value = NULL;
        }

        instance_count++;
    }

    printf("Found %zu TAG_A instances\n\n", instance_count);

    /* Pattern analysis: Are bytes 1-4 constant? */
    printf("Pattern Analysis of bytes 1-4:\n");

    /* Count unique values for bytes 1-4 */
    typedef struct {
        uint32_t value;
        size_t count;
    } value_count_t;

    value_count_t *unique_vals = malloc(sizeof(value_count_t) * instance_count);
    size_t unique_count = 0;

    for (size_t i = 0; i < instance_count; i++) {
        uint32_t val = instances[i].bytes_1_4;

        /* Find if we've seen this value */
        int found = 0;
        for (size_t j = 0; j < unique_count; j++) {
            if (unique_vals[j].value == val) {
                unique_vals[j].count++;
                found = 1;
                break;
            }
        }

        if (!found) {
            unique_vals[unique_count].value = val;
            unique_vals[unique_count].count = 1;
            unique_count++;
        }
    }

    printf("  Unique values: %zu\n", unique_count);
    printf("  Top 20 most common values:\n");

    /* Sort by count (simple bubble sort for top values) */
    for (size_t i = 0; i < unique_count && i < 20; i++) {
        for (size_t j = i + 1; j < unique_count; j++) {
            if (unique_vals[j].count > unique_vals[i].count) {
                value_count_t temp = unique_vals[i];
                unique_vals[i] = unique_vals[j];
                unique_vals[j] = temp;
            }
        }
    }

    for (size_t i = 0; i < unique_count && i < 20; i++) {
        printf("    0x%08x: %zu occurrences (%.1f%%)\n",
               unique_vals[i].value,
               unique_vals[i].count,
               (double)unique_vals[i].count / instance_count * 100.0);
    }

    /* Show examples for top patterns */
    printf("\n  Examples of most common pattern (0x%08x):\n", unique_vals[0].value);
    int shown = 0;
    for (size_t i = 0; i < instance_count && shown < 5; i++) {
        if (instances[i].bytes_1_4 == unique_vals[0].value && instances[i].string_value) {
            printf("    @0x%06zx: byte_5=%3u → \"%s\"\n",
                   instances[i].offset, instances[i].byte_5, instances[i].string_value);
            shown++;
        }
    }

    if (unique_count > 1) {
        printf("\n  Examples of second pattern (0x%08x):\n", unique_vals[1].value);
        shown = 0;
        for (size_t i = 0; i < instance_count && shown < 5; i++) {
            if (instances[i].bytes_1_4 == unique_vals[1].value && instances[i].string_value) {
                printf("    @0x%06zx: byte_5=%3u → \"%s\"\n",
                       instances[i].offset, instances[i].byte_5, instances[i].string_value);
                shown++;
            }
        }
    }

    /* Hypothesis: bytes 1-4 might encode the "context" or "field type" */
    printf("\n  Hypothesis: bytes 1-4 may represent:\n");
    printf("    - Field/property identifier\n");
    printf("    - Context/scope flags\n");
    printf("    - Object type indicator\n");
    printf("    - Reference type\n");

    free(instances);
    free(unique_vals);
}

/* Analyze TAG_F - decode all 28 bytes */
void analyze_tag_f_structure(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->binary.tag_count == 0) return;

    printf("\n=== Deep Analysis: TAG_F Complete Structure ===\n");
    printf("Decoding all 28 bytes of TAG_F...\n\n");

    uint8_t *data = ncs->data;

    printf("Showing first 20 TAG_F instances with complete breakdown:\n\n");

    size_t shown = 0;
    for (size_t i = 0; i < ncs->binary.tag_count && shown < 20; i++) {
        if (ncs->binary.tags[i].type != TAG_F) continue;

        size_t pos = ncs->binary.tags[i].offset;
        if (pos + 28 >= ncs->size) continue;

        printf("TAG_F[%zu] at 0x%06zx:\n", shown, pos);

        /* Byte-by-byte breakdown */
        printf("  [00]: 0x%02x (tag 'f')\n", data[pos]);

        /* Bytes 1-4: unknown */
        uint32_t bytes_1_4 = read_u32_le(data, pos + 1);
        printf("  [01-04]: 0x%08x (u32=%u)\n", bytes_1_4, bytes_1_4);

        /* Bytes 5-8: unknown */
        uint32_t bytes_5_8 = read_u32_le(data, pos + 5);
        printf("  [05-08]: 0x%08x (u32=%u)\n", bytes_5_8, bytes_5_8);

        /* Bytes 9-12: unknown */
        uint32_t bytes_9_12 = read_u32_le(data, pos + 9);
        printf("  [09-12]: 0x%08x (u32=%u)\n", bytes_9_12, bytes_9_12);

        /* Bytes 13-16: unknown */
        uint32_t bytes_13_16 = read_u32_le(data, pos + 13);
        printf("  [13-16]: 0x%08x (u32=%u)\n", bytes_13_16, bytes_13_16);

        /* Bytes 17-20: unknown */
        uint32_t bytes_17_20 = read_u32_le(data, pos + 17);
        printf("  [17-20]: 0x%08x (u32=%u)\n", bytes_17_20, bytes_17_20);

        /* Bytes 21-24: unknown */
        uint32_t bytes_21_24 = read_u32_le(data, pos + 21);
        printf("  [21-24]: 0x%08x (u32=%u)\n", bytes_21_24, bytes_21_24);

        /* Bytes 25-26: unknown */
        uint16_t bytes_25_26 = read_u16_le(data, pos + 25);
        printf("  [25-26]: 0x%04x (u16=%u)\n", bytes_25_26, bytes_25_26);

        /* Byte 27: serial index */
        uint8_t serial = data[pos + 27];
        printf("  [27]: 0x%02x (serial_index=%u) ← KNOWN\n", serial, serial);

        printf("\n");
        shown++;
    }

    /* Pattern analysis */
    printf("Looking for patterns across all TAG_F instances...\n");
    printf("(Analyzing which bytes are constant vs variable)\n\n");

    /* Collect statistics on each byte position */
    typedef struct {
        uint8_t values[256];
        size_t counts[256];
        size_t unique_count;
        size_t total_count;
    } byte_stats_t;

    byte_stats_t stats[28] = {0};

    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        if (ncs->binary.tags[i].type != TAG_F) continue;

        size_t pos = ncs->binary.tags[i].offset;
        if (pos + 28 >= ncs->size) continue;

        for (int b = 0; b < 28; b++) {
            uint8_t val = data[pos + b];

            /* Find or add this value */
            int found = 0;
            for (size_t u = 0; u < stats[b].unique_count; u++) {
                if (stats[b].values[u] == val) {
                    stats[b].counts[u]++;
                    found = 1;
                    break;
                }
            }

            if (!found && stats[b].unique_count < 256) {
                stats[b].values[stats[b].unique_count] = val;
                stats[b].counts[stats[b].unique_count] = 1;
                stats[b].unique_count++;
            }

            stats[b].total_count++;
        }
    }

    printf("Byte position variability (unique values):\n");
    for (int b = 0; b < 28; b++) {
        printf("  Byte [%02d]: %3zu unique values", b, stats[b].unique_count);

        if (stats[b].unique_count == 1) {
            printf(" → CONSTANT (always 0x%02x)", stats[b].values[0]);
        } else if (stats[b].unique_count < 10) {
            printf(" → Limited range: ");
            for (size_t u = 0; u < stats[b].unique_count && u < 5; u++) {
                printf("0x%02x ", stats[b].values[u]);
            }
        }

        printf("\n");
    }
}

void ncs_deep_parse(const ncs_file_t *ncs) {
    if (!ncs) return;

    printf("=================================================\n");
    printf("       DEEP BINARY PARSING - NO SHORTCUTS\n");
    printf("=================================================\n");

    ncs_analyze_tag_sizes(ncs);

    analyze_tag_a_patterns(ncs);
    analyze_tag_f_structure(ncs);

    printf("\n");
    ncs_build_object_tree(ncs);

    printf("\n");
    ncs_correlate_patterns(ncs);

    printf("\n");
    ncs_analyze_containers(ncs);

    printf("\n");
    ncs_decode_objects(ncs);

    printf("\n");
    ncs_decode_field_hashes(ncs);

    printf("\n");
    ncs_output_game_objects(ncs, 10);

    ncs_output_summary(ncs);
}
