#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Analyze container tags: TAG_H, TAG_J, TAG_E */

static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

void analyze_container_tags(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== Container Tag Analysis ===\n");
    printf("Analyzing TAG_H, TAG_J, TAG_E structure...\n\n");

    uint8_t *data = ncs->data;

    /* Analyze TAG_H */
    printf("TAG_H (header/object) analysis:\n");

    size_t tag_h_count = 0;
    int tag_h_has_data = 0;

    /* Look at first 50 TAG_H instances */
    int shown = 0;
    for (size_t i = 0; i < ncs->binary.tag_count && shown < 50; i++) {
        if (ncs->binary.tags[i].type != TAG_H) continue;

        size_t pos = ncs->binary.tags[i].offset;
        tag_h_count++;

        if (shown < 10) {
            printf("  [%d] @0x%06zx: ", shown, pos);

            /* Show next 16 bytes */
            for (int b = 0; b < 16 && pos + b < ncs->size; b++) {
                printf("%02x ", data[pos + b]);
            }
            printf("\n");

            /* Check if bytes after 0x68 are non-zero */
            int non_zero = 0;
            for (int b = 1; b < 16 && pos + b < ncs->size; b++) {
                if (data[pos + b] != 0) non_zero++;
            }
            if (non_zero > 0) tag_h_has_data = 1;
        }

        shown++;
    }

    printf("  Total TAG_H instances: %zu\n", tag_h_count);
    printf("  Has data after tag byte: %s\n", tag_h_has_data ? "YES" : "NO");

    /* Analyze TAG_J */
    printf("\nTAG_J (junction/nested) analysis:\n");

    size_t tag_j_count = 0;
    int tag_j_has_data = 0;

    shown = 0;
    for (size_t i = 0; i < ncs->binary.tag_count && shown < 50; i++) {
        if (ncs->binary.tags[i].type != TAG_J) continue;

        size_t pos = ncs->binary.tags[i].offset;
        tag_j_count++;

        if (shown < 10) {
            printf("  [%d] @0x%06zx: ", shown, pos);

            for (int b = 0; b < 16 && pos + b < ncs->size; b++) {
                printf("%02x ", data[pos + b]);
            }
            printf("\n");

            int non_zero = 0;
            for (int b = 1; b < 16 && pos + b < ncs->size; b++) {
                if (data[pos + b] != 0) non_zero++;
            }
            if (non_zero > 0) tag_j_has_data = 1;
        }

        shown++;
    }

    printf("  Total TAG_J instances: %zu\n", tag_j_count);
    printf("  Has data after tag byte: %s\n", tag_j_has_data ? "YES" : "NO");

    /* Analyze TAG_E */
    printf("\nTAG_E (list/array) analysis:\n");

    size_t tag_e_count = 0;
    int tag_e_has_data = 0;

    shown = 0;
    for (size_t i = 0; i < ncs->binary.tag_count && shown < 50; i++) {
        if (ncs->binary.tags[i].type != TAG_E) continue;

        size_t pos = ncs->binary.tags[i].offset;
        tag_e_count++;

        if (shown < 10) {
            printf("  [%d] @0x%06zx: ", shown, pos);

            for (int b = 0; b < 16 && pos + b < ncs->size; b++) {
                printf("%02x ", data[pos + b]);
            }
            printf("\n");

            int non_zero = 0;
            for (int b = 1; b < 16 && pos + b < ncs->size; b++) {
                if (data[pos + b] != 0) non_zero++;
            }
            if (non_zero > 0) tag_e_has_data = 1;
        }

        shown++;
    }

    printf("  Total TAG_E instances: %zu\n", tag_e_count);
    printf("  Has data after tag byte: %s\n", tag_e_has_data ? "YES" : "NO");

    /* Analyze TAG_L */
    printf("\nTAG_L (list end) analysis:\n");

    shown = 0;
    for (size_t i = 0; i < ncs->binary.tag_count && shown < 10; i++) {
        if (ncs->binary.tags[i].type != TAG_L) continue;

        size_t pos = ncs->binary.tags[i].offset;

        printf("  [%d] @0x%06zx: ", shown, pos);

        for (int b = 0; b < 16 && pos + b < ncs->size; b++) {
            printf("%02x ", data[pos + b]);
        }
        printf("\n");

        shown++;
    }

    /* Check if container tags are actually just single-byte markers or have structure */
    printf("\n=== Container Tag Hypothesis ===\n");
    if (!tag_h_has_data && !tag_j_has_data && !tag_e_has_data) {
        printf("Container tags appear to be SINGLE-BYTE MARKERS with no additional data\n");
        printf("The next byte after TAG_H/J/E is the start of the next tag\n");
    } else {
        printf("Container tags contain ADDITIONAL DATA after the tag byte\n");
        printf("Need to decode this data structure\n");
    }
}

void ncs_analyze_containers(const ncs_file_t *ncs) {
    analyze_container_tags(ncs);
}
