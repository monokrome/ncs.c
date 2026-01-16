#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Read u8 from data */
static uint8_t read_u8(const uint8_t *data, size_t pos) {
    return data[pos];
}

/* Read u16 little-endian from data */
static uint16_t read_u16_le(const uint8_t *data, size_t pos) {
    return (uint16_t)data[pos] | ((uint16_t)data[pos + 1] << 8);
}

/* Read u32 little-endian from data */
static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

/* Extract serial indices from TAG_F locations */
typedef struct {
    uint32_t *indices;
    size_t count;
    size_t capacity;
} serial_index_list_t;

static void add_serial_index(serial_index_list_t *list, uint32_t index) {
    /* Check if already exists */
    for (size_t i = 0; i < list->count; i++) {
        if (list->indices[i] == index) {
            return;
        }
    }

    /* Expand if needed */
    if (list->count >= list->capacity) {
        list->capacity = list->capacity == 0 ? 1024 : list->capacity * 2;
        uint32_t *new_indices = realloc(list->indices, list->capacity * sizeof(uint32_t));
        if (!new_indices) return;
        list->indices = new_indices;
    }

    list->indices[list->count++] = index;
}

/* Compare function for qsort */
static int compare_u32(const void *a, const void *b) {
    uint32_t ua = *(const uint32_t *)a;
    uint32_t ub = *(const uint32_t *)b;
    if (ua < ub) return -1;
    if (ua > ub) return 1;
    return 0;
}

void ncs_extract_serial_indices(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->binary.tag_count == 0) {
        printf("No binary data to analyze\n");
        return;
    }

    printf("\n=== Serial Index Extraction ===\n");

    serial_index_list_t indices_f27 = {0};
    serial_index_list_t indices_a5 = {0};
    serial_index_list_t all_indices = {0};

    uint8_t *data = ncs->data;

    /* Extract from TAG_F at offset +27 */
    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        if (ncs->binary.tags[i].type == TAG_F) {
            size_t tag_pos = ncs->binary.tags[i].offset;
            size_t data_pos = tag_pos + 27;

            if (data_pos < ncs->size) {
                uint8_t byte = data[data_pos];
                uint32_t index;

                /* Read as u8 if < 256, otherwise u16 */
                if (byte < 0xFF) {
                    index = byte;
                } else {
                    /* Try reading as u16 */
                    if (data_pos + 1 < ncs->size) {
                        index = read_u16_le(data, data_pos);
                    } else {
                        continue;
                    }
                }

                if (index > 0 && index < 1000) {
                    add_serial_index(&indices_f27, index);
                    add_serial_index(&all_indices, index);
                }
            }
        }
    }

    /* Extract from TAG_A at offset +5 */
    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        if (ncs->binary.tags[i].type == TAG_A) {
            size_t tag_pos = ncs->binary.tags[i].offset;
            size_t data_pos = tag_pos + 5;

            if (data_pos < ncs->size) {
                uint8_t byte = data[data_pos];
                uint32_t index;

                if (byte < 0xFF) {
                    index = byte;
                } else {
                    if (data_pos + 1 < ncs->size) {
                        index = read_u16_le(data, data_pos);
                    } else {
                        continue;
                    }
                }

                if (index > 0 && index < 1000) {
                    add_serial_index(&indices_a5, index);
                    add_serial_index(&all_indices, index);
                }
            }
        }
    }

    /* Sort indices */
    if (indices_f27.count > 0) {
        qsort(indices_f27.indices, indices_f27.count, sizeof(uint32_t), compare_u32);
    }
    if (indices_a5.count > 0) {
        qsort(indices_a5.indices, indices_a5.count, sizeof(uint32_t), compare_u32);
    }
    if (all_indices.count > 0) {
        qsort(all_indices.indices, all_indices.count, sizeof(uint32_t), compare_u32);
    }

    printf("\nExtraction Results:\n");
    printf("  TAG_F (+27 offset): %zu unique indices\n", indices_f27.count);
    printf("  TAG_A (+5 offset):  %zu unique indices\n", indices_a5.count);
    printf("  Combined unique:    %zu indices\n", all_indices.count);

    if (all_indices.count > 0) {
        printf("\nIndex range: %u - %u\n",
               all_indices.indices[0],
               all_indices.indices[all_indices.count - 1]);

        printf("\nFirst 50 indices:\n");
        size_t show = all_indices.count < 50 ? all_indices.count : 50;
        for (size_t i = 0; i < show; i++) {
            printf("  %3u", all_indices.indices[i]);
            if ((i + 1) % 10 == 0) printf("\n");
        }
        if (show % 10 != 0) printf("\n");

        if (all_indices.count > 50) {
            printf("\nLast 20 indices:\n");
            size_t start = all_indices.count > 20 ? all_indices.count - 20 : 0;
            for (size_t i = start; i < all_indices.count; i++) {
                printf("  %3u", all_indices.indices[i]);
                if ((i - start + 1) % 10 == 0) printf("\n");
            }
            if ((all_indices.count - start) % 10 != 0) printf("\n");
        }
    }

    /* Find gaps */
    if (all_indices.count > 1) {
        printf("\nGaps in sequence:\n");
        int gap_count = 0;
        for (size_t i = 1; i < all_indices.count; i++) {
            uint32_t prev = all_indices.indices[i - 1];
            uint32_t curr = all_indices.indices[i];
            if (curr - prev > 1) {
                printf("  Gap between %u and %u (missing: ", prev, curr);
                for (uint32_t m = prev + 1; m < curr && m < prev + 10; m++) {
                    printf("%u ", m);
                }
                if (curr - prev > 10) printf("... ");
                printf(")\n");
                gap_count++;
                if (gap_count >= 10) {
                    printf("  ... (more gaps exist)\n");
                    break;
                }
            }
        }
        if (gap_count == 0) {
            printf("  No gaps - continuous sequence!\n");
        }
    }

    free(indices_f27.indices);
    free(indices_a5.indices);
    free(all_indices.indices);
}

/* Decode values at tag locations - COMPLETE BINARY PARSING */
void ncs_decode_tag_values(const ncs_file_t *ncs, int limit) {
    if (!ncs || !ncs->data || ncs->binary.tag_count == 0) return;

    printf("\n=== Complete Binary Tag Decoding ===\n");
    printf("Parsing actual binary structures at each tag location\n\n");

    uint8_t *data = ncs->data;
    size_t show_count = limit > 0 ? (size_t)limit : 100;
    if (show_count > ncs->binary.tag_count) {
        show_count = ncs->binary.tag_count;
    }

    for (size_t i = 0; i < show_count; i++) {
        ncs_tag_t *tag = &ncs->binary.tags[i];
        size_t pos = tag->offset;

        printf("[%5zu] @0x%06zx %s\n", i, pos, ncs_tag_name(tag->type));

        /* Show next 32 bytes as hex for context */
        printf("  Raw: ");
        for (int j = 0; j < 32 && pos + j < ncs->size; j++) {
            printf("%02x ", data[pos + j]);
            if (j == 15) printf("\n       ");
        }
        printf("\n");

        /* Decode structure based on tag type */
        switch (tag->type) {
            case TAG_A:
                /* String reference: 'a' + ? + index at +5 */
                if (pos + 6 <= ncs->size) {
                    /* Check byte at +5 for index (u8 or u16) */
                    uint8_t idx_u8 = data[pos + 5];
                    uint16_t idx_u16 = read_u16_le(data, pos + 5);

                    printf("  Structure: [tag='a'] [...5 bytes...] [index@+5]\n");
                    printf("  → Bytes +1 to +4: %02x %02x %02x %02x\n",
                           data[pos+1], data[pos+2], data[pos+3], data[pos+4]);
                    printf("  → Index @+5: %u (as u8) or %u (as u16)\n", idx_u8, idx_u16);

                    /* Try to find string using u8 index first */
                    uint32_t str_idx = idx_u8 < 0xFF ? idx_u8 : idx_u16;
                    if (str_idx < ncs->strings.count && ncs->strings.strings[str_idx]) {
                        printf("  → String[%u]: \"%s\"\n", str_idx, ncs->strings.strings[str_idx]);
                    }
                }
                break;

            case TAG_B:
                /* Boolean/u32: 'b' + u32 value */
                if (pos + 5 <= ncs->size) {
                    uint32_t val = read_u32_le(data, pos + 1);
                    printf("  Structure: [tag='b'] [u32 value=0x%08x (%u)]\n", val, val);
                    if (val == 0 || val == 1) {
                        printf("  → Boolean: %s\n", val ? "true" : "false");
                    }
                }
                break;

            case TAG_C:
                /* u32 or float32: 'c' + 4 bytes */
                if (pos + 5 <= ncs->size) {
                    uint32_t val_u32 = read_u32_le(data, pos + 1);
                    float val_f32;
                    memcpy(&val_f32, &val_u32, 4);
                    printf("  Structure: [tag='c'] [4 bytes=0x%08x]\n", val_u32);
                    printf("  → As u32: %u\n", val_u32);
                    printf("  → As f32: %f\n", val_f32);
                }
                break;

            case TAG_E:
                /* List/array: 'e' + ? */
                printf("  Structure: [tag='e'] [list/array marker]\n");
                /* Show following bytes to understand list structure */
                if (pos + 9 <= ncs->size) {
                    printf("  → Following bytes: ");
                    for (int j = 1; j < 9 && pos + j < ncs->size; j++) {
                        printf("%02x ", data[pos + j]);
                    }
                    printf("\n");
                }
                break;

            case TAG_F:
                /* Field/property: 'f' + complex structure */
                printf("  Structure: [tag='f'] [field/property]\n");
                if (pos + 28 <= ncs->size) {
                    /* Check for serial index at +27 */
                    uint8_t serial_idx = data[pos + 27];
                    printf("  → @+27 (serial index?): %u\n", serial_idx);
                }
                /* Show structure bytes */
                if (pos + 16 <= ncs->size) {
                    printf("  → @+1 to +8: ");
                    for (int j = 1; j < 9; j++) {
                        printf("%02x ", data[pos + j]);
                    }
                    printf("\n");
                }
                break;

            case TAG_H:
                /* Header/structure: 'h' + ? */
                printf("  Structure: [tag='h'] [header/structure marker]\n");
                if (pos + 9 <= ncs->size) {
                    printf("  → Following bytes: ");
                    for (int j = 1; j < 9 && pos + j < ncs->size; j++) {
                        printf("%02x ", data[pos + j]);
                    }
                    printf("\n");
                }
                break;

            case TAG_I:
                /* Index/ID: 'i' + u32 value */
                if (pos + 5 <= ncs->size) {
                    uint32_t idx = read_u32_le(data, pos + 1);
                    printf("  Structure: [tag='i'] [u32 index=%u (0x%08x)]\n", idx, idx);
                }
                break;

            case TAG_J:
                /* Junction/nested: 'j' + ? */
                printf("  Structure: [tag='j'] [junction/nested marker]\n");
                if (pos + 9 <= ncs->size) {
                    printf("  → Following bytes: ");
                    for (int j = 1; j < 9 && pos + j < ncs->size; j++) {
                        printf("%02x ", data[pos + j]);
                    }
                    printf("\n");
                }
                break;

            case TAG_L:
                /* List terminator: 'l' + ? */
                printf("  Structure: [tag='l'] [list/array end marker]\n");
                if (pos + 5 <= ncs->size) {
                    printf("  → Following bytes: ");
                    for (int j = 1; j < 5 && pos + j < ncs->size; j++) {
                        printf("%02x ", data[pos + j]);
                    }
                    printf("\n");
                }
                break;

            case TAG_X: {
                /* Extended/variable data: 'x' + variable content */
                ncs_tag_x_t tag_x;
                size_t bytes_read = ncs_parse_tag_x(ncs, pos, &tag_x);
                if (bytes_read > 0) {
                    printf("  Structure: [tag='x'] [variable-length data, %zu bytes]\n", tag_x.size);
                    switch (tag_x.type) {
                        case TAG_X_EMPTY:
                            printf("  → Type: Empty\n");
                            break;
                        case TAG_X_STRING: {
                            char str[256];
                            ncs_decode_tag_x_string(&tag_x, str, sizeof(str));
                            printf("  → Type: String enum/identifier\n");
                            printf("  → Value: \"%s\"\n", str);
                            break;
                        }
                        case TAG_X_NUMERIC_PARAMS: {
                            double values[16];
                            size_t count = ncs_decode_tag_x_numeric_params(&tag_x, values, 16);
                            printf("  → Type: Numeric parameters\n");
                            printf("  → Values (%zu): [", count);
                            for (size_t j = 0; j < count && j < 8; j++) {
                                printf("%.6f", values[j]);
                                if (j < count - 1 && j < 7) printf(", ");
                            }
                            if (count > 8) printf(", ...");
                            printf("]\n");
                            break;
                        }
                        case TAG_X_BINARY:
                            printf("  → Type: Binary data\n");
                            break;
                    }
                    ncs_free_tag_x(&tag_x);
                }
                break;
            }

            default:
                printf("  → Unknown tag type\n");
                break;
        }

        printf("\n");
    }

    if (ncs->binary.tag_count > show_count) {
        printf("... (%zu more tags)\n", ncs->binary.tag_count - show_count);
    }
}
