#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>

/* Analyze byte patterns across all tags to understand structure */
void ncs_analyze_tag_structures(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->binary.tag_count == 0) return;

    printf("\n=== Comprehensive Tag Structure Analysis ===\n");
    printf("Analyzing %zu tags to understand binary format\n\n", ncs->binary.tag_count);

    uint8_t *data = ncs->data;

    /* Analyze each tag type separately */
    ncs_tag_type_t tag_types[] = {TAG_A, TAG_B, TAG_C, TAG_E, TAG_F, TAG_H, TAG_I, TAG_J, TAG_L};
    const char *tag_names[] = {"TAG_A", "TAG_B", "TAG_C", "TAG_E", "TAG_F", "TAG_H", "TAG_I", "TAG_J", "TAG_L"};
    int num_types = 9;

    for (int t = 0; t < num_types; t++) {
        ncs_tag_type_t tag_type = tag_types[t];
        const char *tag_name = tag_names[t];

        /* Count tags of this type */
        size_t count = 0;
        for (size_t i = 0; i < ncs->binary.tag_count; i++) {
            if (ncs->binary.tags[i].type == tag_type) count++;
        }

        if (count == 0) continue;

        printf("=== %s Analysis (%zu occurrences) ===\n", tag_name, count);

        /* Show first 10 examples with complete byte layout */
        size_t shown = 0;
        for (size_t i = 0; i < ncs->binary.tag_count && shown < 10; i++) {
            if (ncs->binary.tags[i].type != tag_type) continue;

            size_t pos = ncs->binary.tags[i].offset;
            printf("\n  Example %zu at offset 0x%06zx:\n", shown + 1, pos);

            /* Show next 48 bytes in groups of 8 */
            for (int row = 0; row < 6; row++) {
                printf("    +%02d: ", row * 8);
                for (int col = 0; col < 8; col++) {
                    size_t offset = row * 8 + col;
                    if (pos + offset < ncs->size) {
                        printf("%02x ", data[pos + offset]);
                    } else {
                        printf("   ");
                    }
                }

                /* Show ASCII representation */
                printf(" |");
                for (int col = 0; col < 8; col++) {
                    size_t offset = row * 8 + col;
                    if (pos + offset < ncs->size) {
                        uint8_t byte = data[pos + offset];
                        printf("%c", (byte >= 32 && byte < 127) ? byte : '.');
                    }
                }
                printf("|");

                /* Add annotations for known offsets */
                if (tag_type == TAG_A && row == 0) {
                    printf(" <- bytes 0-4: tag + data, byte 5: str_idx");
                } else if (tag_type == TAG_F && row == 3) {
                    printf(" <- includes byte 27: serial_idx");
                }
                printf("\n");
            }

            /* Decode specific values based on tag type */
            switch (tag_type) {
                case TAG_A:
                    if (pos + 6 <= ncs->size) {
                        uint8_t idx = data[pos + 5];
                        if (idx < ncs->strings.count) {
                            printf("    → String[%u]: \"%s\"\n", idx,
                                   ncs->strings.strings[idx]);
                        }
                    }
                    break;
                case TAG_F:
                    if (pos + 28 <= ncs->size) {
                        uint8_t serial = data[pos + 27];
                        printf("    → Serial index: %u\n", serial);
                    }
                    break;
                case TAG_I:
                    if (pos + 5 <= ncs->size) {
                        uint32_t idx = (uint32_t)data[pos + 1] |
                                       ((uint32_t)data[pos + 2] << 8) |
                                       ((uint32_t)data[pos + 3] << 16) |
                                       ((uint32_t)data[pos + 4] << 24);
                        printf("    → Index value: 0x%08x (%u)\n", idx, idx);
                    }
                    break;
                default:
                    break;
            }

            shown++;
        }

        printf("\n");
    }

    printf("=== Tag Sequence Analysis ===\n");
    printf("Showing first 50 tags to understand nesting/hierarchy:\n\n");
    int depth = 0;
    for (size_t i = 0; i < 50 && i < ncs->binary.tag_count; i++) {
        ncs_tag_t *tag = &ncs->binary.tags[i];

        /* Adjust depth for list markers */
        if (tag->type == TAG_L) depth--;
        if (depth < 0) depth = 0;

        /* Indent based on depth */
        for (int d = 0; d < depth; d++) printf("  ");

        printf("[%3zu] %s", i, ncs_tag_name(tag->type));

        /* Show decoded value for simple types */
        if (tag->type == TAG_A && tag->offset + 6 <= ncs->size) {
            uint8_t idx = data[tag->offset + 5];
            if (idx < ncs->strings.count) {
                printf(" = \"%s\"", ncs->strings.strings[idx]);
            }
        }

        printf("\n");

        /* Adjust depth for container markers */
        if (tag->type == TAG_E || tag->type == TAG_H || tag->type == TAG_J) {
            depth++;
        }
    }
}
