#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Decode complete objects - show every byte and its meaning */

static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

static uint16_t read_u16_le(const uint8_t *data, size_t pos) {
    return (uint16_t)data[pos] | ((uint16_t)data[pos + 1] << 8);
}

/* Calculate size of a tag (how many bytes until next tag?) */
static size_t get_tag_size(const ncs_file_t *ncs, size_t tag_idx) {
    if (tag_idx >= ncs->binary.tag_count) return 0;

    size_t this_offset = ncs->binary.tags[tag_idx].offset;
    size_t next_offset;

    if (tag_idx + 1 < ncs->binary.tag_count) {
        next_offset = ncs->binary.tags[tag_idx + 1].offset;
    } else {
        next_offset = ncs->size;
    }

    return next_offset - this_offset;
}

/* Decode a single tag completely */
void decode_complete_tag(const ncs_file_t *ncs, size_t tag_idx) {
    if (tag_idx >= ncs->binary.tag_count) return;

    ncs_tag_t *tag = &ncs->binary.tags[tag_idx];
    uint8_t *data = ncs->data;
    size_t pos = tag->offset;
    size_t tag_size = get_tag_size(ncs, tag_idx);

    printf("\n[%zu] @0x%06zx %s (size=%zu bytes)\n",
           tag_idx, pos, ncs_tag_name(tag->type), tag_size);

    /* Show raw hex */
    printf("  Raw: ");
    for (size_t i = 0; i < tag_size && i < 64; i++) {
        printf("%02x ", data[pos + i]);
        if ((i + 1) % 16 == 0 && i + 1 < tag_size) printf("\n       ");
    }
    if (tag_size > 64) printf("... (%zu more)", tag_size - 64);
    printf("\n");

    /* Decode by type */
    switch (tag->type) {
        case TAG_A:
            printf("  Decode:\n");
            printf("    [0]:     0x%02x  (tag 'a')\n", data[pos]);
            if (pos + 5 <= ncs->size) {
                printf("    [1-4]:   0x%08x  (field/context identifier?)\n", read_u32_le(data, pos + 1));
                uint8_t idx = data[pos + 5];
                printf("    [5]:     0x%02x  (string index = %u)\n", idx, idx);
                if (idx < ncs->strings.count && ncs->strings.strings[idx]) {
                    printf("    → String: \"%s\"\n", ncs->strings.strings[idx]);
                }
            }
            break;

        case TAG_B:
            printf("  Decode:\n");
            printf("    [0]:     0x%02x  (tag 'b')\n", data[pos]);
            if (pos + 5 <= ncs->size) {
                uint32_t val = read_u32_le(data, pos + 1);
                printf("    [1-4]:   0x%08x  (value = %u)\n", val, val);
                if (val == 0 || val == 1) {
                    printf("    → Boolean: %s\n", val ? "true" : "false");
                }
            }
            break;

        case TAG_C:
            printf("  Decode:\n");
            printf("    [0]:     0x%02x  (tag 'c')\n", data[pos]);
            if (pos + 5 <= ncs->size) {
                uint32_t val_u32 = read_u32_le(data, pos + 1);
                float val_f32;
                memcpy(&val_f32, &val_u32, 4);
                printf("    [1-4]:   0x%08x  (as u32 = %u, as f32 = %f)\n",
                       val_u32, val_u32, val_f32);
            }
            break;

        case TAG_F:
            printf("  Decode:\n");
            printf("    [0]:     0x%02x  (tag 'f')\n", data[pos]);
            if (pos + 28 <= ncs->size) {
                printf("    [1-4]:   0x%08x\n", read_u32_le(data, pos + 1));
                printf("    [5-8]:   0x%08x\n", read_u32_le(data, pos + 5));
                printf("    [9-12]:  0x%08x\n", read_u32_le(data, pos + 9));
                printf("    [13-16]: 0x%08x\n", read_u32_le(data, pos + 13));
                printf("    [17-20]: 0x%08x\n", read_u32_le(data, pos + 17));
                printf("    [21-24]: 0x%08x\n", read_u32_le(data, pos + 21));
                printf("    [25-26]: 0x%04x\n", read_u16_le(data, pos + 25));
                printf("    [27]:    0x%02x  (serial index = %u)\n", data[pos + 27], data[pos + 27]);
            }
            break;

        case TAG_I:
            printf("  Decode:\n");
            printf("    [0]:     0x%02x  (tag 'i')\n", data[pos]);
            if (pos + 5 <= ncs->size) {
                uint32_t idx = read_u32_le(data, pos + 1);
                printf("    [1-4]:   0x%08x  (index/id = %u)\n", idx, idx);
            }
            break;

        case TAG_H:
        case TAG_J:
        case TAG_E:
            printf("  Decode:\n");
            printf("    [0]:     0x%02x  (tag '%c' - container marker)\n",
                   data[pos], (char)data[pos]);
            /* Container tags - show following bytes if any before next tag */
            if (tag_size > 1) {
                printf("    [1-%zu]: ", tag_size - 1);
                for (size_t i = 1; i < tag_size && i < 16; i++) {
                    printf("%02x ", data[pos + i]);
                }
                if (tag_size > 16) printf("...");
                printf("  (container metadata?)\n");
            } else {
                printf("    Single byte marker - no additional data\n");
            }
            break;

        case TAG_L:
            printf("  Decode:\n");
            printf("    [0]:     0x%02x  (tag 'l' - list/container end)\n", data[pos]);
            if (tag_size > 1) {
                printf("    [1-%zu]: ", tag_size - 1);
                for (size_t i = 1; i < tag_size && i < 16; i++) {
                    printf("%02x ", data[pos + i]);
                }
                if (tag_size > 16) printf("...");
                printf("\n");
            }
            break;

        default:
            break;
    }
}

/* Decode a complete object (container and all its children) */
void decode_complete_object(const ncs_file_t *ncs, size_t start_tag_idx, int max_tags) {
    if (start_tag_idx >= ncs->binary.tag_count) return;

    printf("\n=== Decoding Complete Object Starting at Tag %zu ===\n", start_tag_idx);

    int depth = 0;
    size_t decoded = 0;

    for (size_t i = start_tag_idx; i < ncs->binary.tag_count && decoded < (size_t)max_tags; i++) {
        ncs_tag_t *tag = &ncs->binary.tags[i];

        /* Show indentation based on depth */
        for (int d = 0; d < depth; d++) printf("  ");

        decode_complete_tag(ncs, i);

        /* Adjust depth */
        if (tag->type == TAG_L) {
            depth--;
            if (depth <= 0) {
                /* End of top-level object */
                break;
            }
        } else if (tag->type == TAG_E || tag->type == TAG_H || tag->type == TAG_J) {
            depth++;
        }

        decoded++;
    }
}

void ncs_decode_objects(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== Complete Object Decoding ===\n");
    printf("Decoding first 3 complete objects with all bytes explained\n");

    /* Decode first 3 objects */
    int object_num = 0;
    size_t tag_idx = 0;
    int depth = 0;

    for (size_t i = 0; i < ncs->binary.tag_count && object_num < 3; i++) {
        ncs_tag_t *tag = &ncs->binary.tags[i];

        if (depth == 0 && (tag->type == TAG_H || tag->type == TAG_J || tag->type == TAG_E)) {
            /* Start of top-level object */
            printf("\n========================================\n");
            printf("OBJECT %d\n", object_num + 1);
            printf("========================================\n");

            decode_complete_object(ncs, i, 50);
            object_num++;

            /* Skip past this object */
            int obj_depth = 1;
            for (size_t j = i + 1; j < ncs->binary.tag_count; j++) {
                ncs_tag_t *next = &ncs->binary.tags[j];
                if (next->type == TAG_L) obj_depth--;
                else if (next->type == TAG_E || next->type == TAG_H || next->type == TAG_J) obj_depth++;

                if (obj_depth == 0) {
                    i = j;
                    break;
                }
            }
        }

        /* Track depth */
        if (tag->type == TAG_L) depth--;
        else if (tag->type == TAG_E || tag->type == TAG_H || tag->type == TAG_J) depth++;
        if (depth < 0) depth = 0;
    }
}
