#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Determine actual tag sizes - not gap to next tag, but intrinsic size */

void analyze_tag_intrinsic_sizes(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== Tag Intrinsic Size Analysis ===\n");
    printf("Determining actual byte size of each tag type\n\n");

    /* For each tag type, check minimum gap to next tag */
    typedef struct {
        ncs_tag_type_t type;
        size_t min_gap;
        size_t max_gap;
        size_t total_gaps;
        size_t count;
    } gap_stats_t;

    gap_stats_t stats[256] = {0};
    for (int i = 0; i < 256; i++) {
        stats[i].type = i;
        stats[i].min_gap = SIZE_MAX;
    }

    for (size_t i = 0; i < ncs->binary.tag_count - 1; i++) {
        ncs_tag_t *tag = &ncs->binary.tags[i];
        ncs_tag_t *next = &ncs->binary.tags[i + 1];

        size_t gap = next->offset - tag->offset;
        uint8_t type = (uint8_t)tag->type;

        if (gap < stats[type].min_gap) stats[type].min_gap = gap;
        if (gap > stats[type].max_gap) stats[type].max_gap = gap;
        stats[type].total_gaps += gap;
        stats[type].count++;
    }

    printf("Tag Type         Count    Min    Max    Avg    Conclusion\n");
    printf("------------------------------------------------------------\n");

    ncs_tag_type_t types[] = {TAG_A, TAG_B, TAG_C, TAG_E, TAG_F, TAG_H, TAG_I, TAG_J, TAG_L};
    const char *names[] = {"TAG_A", "TAG_B", "TAG_C", "TAG_E", "TAG_F", "TAG_H", "TAG_I", "TAG_J", "TAG_L"};

    for (int t = 0; t < 9; t++) {
        uint8_t type = (uint8_t)types[t];
        if (stats[type].count == 0) continue;

        size_t avg = stats[type].total_gaps / stats[type].count;

        printf("%-16s %5zu  %5zu  %5zu  %5zu    ",
               names[t], stats[type].count, stats[type].min_gap,
               stats[type].max_gap, avg);

        if (stats[type].min_gap == stats[type].max_gap) {
            printf("FIXED SIZE = %zu bytes\n", stats[type].min_gap);
        } else if (stats[type].min_gap == 1) {
            printf("SINGLE BYTE (container marker)\n");
        } else {
            printf("VARIABLE (depends on data)\n");
        }
    }

    /* Now verify our hypotheses by looking at actual bytes */
    printf("\n=== Verifying Tag Sizes ===\n\n");

    /* TAG_A: Should be 6 bytes (tag + 4 bytes + string index) */
    printf("TAG_A verification:\n");
    int tag_a_all_6 = 1;
    for (size_t i = 0; i < ncs->binary.tag_count - 1 && i < 100; i++) {
        if (ncs->binary.tags[i].type != TAG_A) continue;
        if (ncs->binary.tags[i + 1].offset - ncs->binary.tags[i].offset != 6) {
            tag_a_all_6 = 0;
            break;
        }
    }
    printf("  First 100 instances all 6 bytes: %s\n", tag_a_all_6 ? "YES" : "NO");

    /* TAG_B: Should be 5 bytes (tag + u32) */
    printf("\nTAG_B verification:\n");
    int tag_b_all_5 = 1;
    for (size_t i = 0; i < ncs->binary.tag_count - 1 && i < 100; i++) {
        if (ncs->binary.tags[i].type != TAG_B) continue;
        if (ncs->binary.tags[i + 1].offset - ncs->binary.tags[i].offset != 5) {
            tag_b_all_5 = 0;
            break;
        }
    }
    printf("  First 100 instances all 5 bytes: %s\n", tag_b_all_5 ? "YES" : "NO");

    /* TAG_F: Should be 28 bytes */
    printf("\nTAG_F verification:\n");
    int tag_f_all_28 = 1;
    for (size_t i = 0; i < ncs->binary.tag_count - 1 && i < 100; i++) {
        if (ncs->binary.tags[i].type != TAG_F) continue;
        if (ncs->binary.tags[i + 1].offset - ncs->binary.tags[i].offset != 28) {
            tag_f_all_28 = 0;
            printf("  Exception at tag %zu: size = %zu\n",
                   i, ncs->binary.tags[i + 1].offset - ncs->binary.tags[i].offset);
            break;
        }
    }
    printf("  First 100 instances all 28 bytes: %s\n", tag_f_all_28 ? "YES" : "NO");

    /* Container tags: Should be 1 byte */
    printf("\nContainer tag verification:\n");
    int containers_all_1 = 1;
    for (size_t i = 0; i < ncs->binary.tag_count - 1 && i < 500; i++) {
        ncs_tag_type_t type = ncs->binary.tags[i].type;
        if (type != TAG_H && type != TAG_J && type != TAG_E && type != TAG_L) continue;

        size_t gap = ncs->binary.tags[i + 1].offset - ncs->binary.tags[i].offset;
        if (gap != 1) {
            containers_all_1 = 0;
            printf("  %s at tag %zu: gap = %zu (next tag: %s)\n",
                   ncs_tag_name(type), i, gap, ncs_tag_name(ncs->binary.tags[i + 1].type));
            if (containers_all_1 == 0) break; /* Show just first exception */
        }
    }
    if (containers_all_1) {
        printf("  First 500 instances all 1 byte: YES\n");
    }

    printf("\n=== Conclusion ===\n");
    printf("TAG_A:   6 bytes  (0x61 + u32 context + u8 string_index)\n");
    printf("TAG_B:   5 bytes  (0x62 + u32 value)\n");
    printf("TAG_C:   5 bytes  (0x63 + u32/f32 value)\n");
    printf("TAG_E:   1 byte   (0x65 list start marker)\n");
    printf("TAG_F:  28 bytes  (0x66 + 26 bytes data + u8 serial_index)\n");
    printf("TAG_H:   1 byte   (0x68 object/header marker)\n");
    printf("TAG_I:   5 bytes  (0x69 + u32 index)\n");
    printf("TAG_J:   1 byte   (0x6a junction/nested marker)\n");
    printf("TAG_L:   1 byte   (0x6c list end marker)\n");
}

void ncs_analyze_tag_sizes(const ncs_file_t *ncs) {
    analyze_tag_intrinsic_sizes(ncs);
}
