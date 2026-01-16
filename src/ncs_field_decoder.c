#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Decode TAG_A field name hashes by analyzing what strings they reference */

static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

typedef struct {
    uint32_t hash;
    char **values;          /* All string values this hash references */
    size_t value_count;
    size_t value_capacity;
    char *inferred_name;    /* Inferred field name based on values */
} field_hash_t;

/* Infer field name from the string values */
static const char *infer_field_name(const char **values, size_t count) {
    if (count == 0) return "Unknown";

    /* Check if all values are the same */
    int all_same = 1;
    for (size_t i = 1; i < count; i++) {
        if (strcmp(values[0], values[i]) != 0) {
            all_same = 0;
            break;
        }
    }

    if (all_same) {
        /* Single constant value - likely a flag or enum */
        if (strcmp(values[0], "SelfAndSubs") == 0) return "TargetMode";
        if (strcmp(values[0], "Ammo") == 0) return "ItemType";
        if (strcmp(values[0], "Root") == 0) return "HierarchyRoot";
    }

    /* Check for common patterns */
    int has_part = 0, has_attr = 0, has_ui = 0, has_path = 0, has_firmware = 0;
    for (size_t i = 0; i < count; i++) {
        if (strstr(values[i], "part_")) has_part = 1;
        if (strstr(values[i], "attr_")) has_attr = 1;
        if (strstr(values[i], "uistat_")) has_ui = 1;
        if (strstr(values[i], "/Game/")) has_path = 1;
        if (strstr(values[i], "firmware_")) has_firmware = 1;
    }

    if (has_part) return "PartName";
    if (has_attr) return "AttributeName";
    if (has_ui) return "UIStatName";
    if (has_path) return "AssetPath";
    if (has_firmware) return "FirmwareAspect";

    /* Check prefixes of first value */
    if (strstr(values[0], "weapon_")) return "WeaponType";
    if (strstr(values[0], "action_skill_")) return "ActionSkillMod";
    if (strstr(values[0], "/Script/")) return "ClassName";

    return "Property";
}

void ncs_decode_field_hashes(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== Decoding TAG_A Field Name Hashes ===\n\n");
    printf("Building hash -> field name mapping from observed data...\n\n");

    uint8_t *data = ncs->data;

    /* Collect all TAG_A instances and group by hash */
    field_hash_t *hashes = malloc(sizeof(field_hash_t) * 500);
    size_t hash_count = 0;

    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        if (ncs->binary.tags[i].type != TAG_A) continue;

        size_t pos = ncs->binary.tags[i].offset;
        if (pos + 6 >= ncs->size) continue;

        uint32_t hash = read_u32_le(data, pos + 1);
        uint8_t str_idx = data[pos + 5];

        if (str_idx >= ncs->strings.count || !ncs->strings.strings[str_idx]) continue;

        /* Find or create hash entry */
        field_hash_t *hash_entry = NULL;
        for (size_t h = 0; h < hash_count; h++) {
            if (hashes[h].hash == hash) {
                hash_entry = &hashes[h];
                break;
            }
        }

        if (!hash_entry && hash_count < 500) {
            hash_entry = &hashes[hash_count++];
            hash_entry->hash = hash;
            hash_entry->value_capacity = 50;
            hash_entry->values = malloc(sizeof(char*) * hash_entry->value_capacity);
            hash_entry->value_count = 0;
            hash_entry->inferred_name = NULL;
        }

        if (hash_entry && hash_entry->value_count < hash_entry->value_capacity) {
            /* Check if value already recorded */
            int found = 0;
            for (size_t v = 0; v < hash_entry->value_count; v++) {
                if (strcmp(hash_entry->values[v], ncs->strings.strings[str_idx]) == 0) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                hash_entry->values[hash_entry->value_count++] = ncs->strings.strings[str_idx];
            }
        }
    }

    /* Infer field names */
    for (size_t h = 0; h < hash_count; h++) {
        hashes[h].inferred_name = (char*)infer_field_name((const char**)hashes[h].values,
                                                           hashes[h].value_count);
    }

    /* Sort by occurrence count (value_count) */
    for (size_t i = 0; i < hash_count; i++) {
        for (size_t j = i + 1; j < hash_count; j++) {
            if (hashes[j].value_count > hashes[i].value_count) {
                field_hash_t temp = hashes[i];
                hashes[i] = hashes[j];
                hashes[j] = temp;
            }
        }
    }

    printf("Discovered %zu unique field hashes:\n\n", hash_count);
    printf("%-12s %-20s %5s   %s\n", "Hash", "Inferred Name", "Count", "Sample Values");
    printf("%-12s %-20s %5s   %s\n", "----------", "------------------", "-----", "--------------------");

    for (size_t h = 0; h < hash_count && h < 50; h++) {
        printf("0x%08x   %-20s %5zu   ",
               hashes[h].hash,
               hashes[h].inferred_name,
               hashes[h].value_count);

        /* Show first 3 unique values */
        for (size_t v = 0; v < hashes[h].value_count && v < 3; v++) {
            printf("\"%s\"", hashes[h].values[v]);
            if (v < hashes[h].value_count - 1 && v < 2) printf(", ");
        }
        if (hashes[h].value_count > 3) {
            printf(" ... (+%zu more)", hashes[h].value_count - 3);
        }
        printf("\n");
    }

    /* Now reconstruct objects with actual field names */
    printf("\n\n=== Reconstructed Game Objects (with field names) ===\n\n");
    printf("Showing first 5 objects with decoded field names:\n\n");

    /* Find container tags (TAG_H, TAG_J, TAG_E) and reconstruct their contents */
    int objects_shown = 0;
    for (size_t i = 0; i < ncs->binary.tag_count && objects_shown < 5; i++) {
        if (ncs->binary.tags[i].type != TAG_H && ncs->binary.tags[i].type != TAG_J) continue;

        printf("=== Object %d (type=%s, offset=0x%zx) ===\n",
               objects_shown + 1,
               ncs_tag_name(ncs->binary.tags[i].type),
               ncs->binary.tags[i].offset);

        /* Show contents until matching TAG_L or next container */
        size_t depth = 1;
        for (size_t j = i + 1; j < ncs->binary.tag_count && depth > 0; j++) {
            ncs_tag_type_t tag = ncs->binary.tags[j].type;
            size_t pos = ncs->binary.tags[j].offset;

            if (tag == TAG_L) {
                depth--;
                if (depth == 0) break;
                printf("%*s}\n", (int)(depth * 2), "");
                continue;
            }

            if (tag == TAG_H || tag == TAG_J || tag == TAG_E) {
                printf("%*s%s {\n", (int)(depth * 2), "", ncs_tag_name(tag));
                depth++;
                continue;
            }

            if (tag == TAG_A && pos + 6 < ncs->size) {
                uint32_t hash = read_u32_le(data, pos + 1);
                uint8_t str_idx = data[pos + 5];

                /* Find field name */
                const char *field_name = "Unknown";
                for (size_t h = 0; h < hash_count; h++) {
                    if (hashes[h].hash == hash) {
                        field_name = hashes[h].inferred_name;
                        break;
                    }
                }

                const char *value = "";
                if (str_idx < ncs->strings.count && ncs->strings.strings[str_idx]) {
                    value = ncs->strings.strings[str_idx];
                }

                printf("%*s.%s = \"%s\"\n", (int)(depth * 2), "", field_name, value);
            } else if (tag == TAG_B && pos + 5 < ncs->size) {
                uint32_t val = read_u32_le(data, pos + 1);
                printf("%*svalue_u32 = %u (0x%08x)\n", (int)(depth * 2), "", val, val);
            } else if (tag == TAG_I && pos + 5 < ncs->size) {
                uint32_t val = read_u32_le(data, pos + 1);
                printf("%*sindex = %u\n", (int)(depth * 2), "", val);
            } else if (tag == TAG_C && pos + 5 < ncs->size) {
                uint32_t val = read_u32_le(data, pos + 1);
                float fval = *(float*)&val;
                printf("%*snumeric = %u / %f\n", (int)(depth * 2), "", val, fval);
            }

            /* Limit output per object */
            if (j - i > 50) break;
        }

        printf("\n");
        objects_shown++;
    }

    /* Cleanup */
    for (size_t h = 0; h < hash_count; h++) {
        free(hashes[h].values);
    }
    free(hashes);
}
