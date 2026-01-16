#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Check if a string looks like a part name */
static int is_part_name(const char *str) {
    if (!str || strlen(str) < 5) return 0;

    /* Part names typically match patterns like:
     * - MANUFACTURER_TYPE_Slot_Variant (e.g., DAD_PS_Barrel_01)
     * - part_slot_variant (e.g., part_ra_armor_segment_primary)
     * - comp_XX_legendary_name (e.g., comp_05_legendary_Fisheye)
     * - uni_name (e.g., uni_fisheye)
     */

    /* Check for manufacturer prefixes */
    const char *manufacturers[] = {
        "BOR_", "DAD_", "JAK_", "MAL_", "ORD_", "TED_", "TOR_", "VLA_",
        NULL
    };

    for (int i = 0; manufacturers[i] != NULL; i++) {
        if (strncmp(str, manufacturers[i], strlen(manufacturers[i])) == 0) {
            return 1;
        }
    }

    /* Check for part_ prefix */
    if (strncmp(str, "part_", 5) == 0) {
        return 1;
    }

    /* Check for comp_ prefix (compositions) */
    if (strncmp(str, "comp_", 5) == 0) {
        return 1;
    }

    /* Check for uni_ prefix (unique parts) */
    if (strncmp(str, "uni_", 4) == 0) {
        return 1;
    }

    /* Check for shield/armor prefixes */
    if (strstr(str, "_shield") || strstr(str, "_armor")) {
        if (islower(str[0])) return 1;
    }

    return 0;
}

/* Check if a string looks like an item type (root inventory entry) */
static int is_item_type(const char *str) {
    if (!str || strlen(str) < 5) return 0;

    /* Item types are like: DAD_PS, BOR_SG, etc. (MANUFACTURER_TYPE) */
    const char *manufacturers[] = {
        "BOR_", "DAD_", "JAK_", "MAL_", "ORD_", "TED_", "TOR_", "VLA_",
        NULL
    };

    const char *weapon_types[] = {
        "AR", "HW", "PS", "SG", "SM", "SR", NULL
    };

    for (int i = 0; manufacturers[i] != NULL; i++) {
        if (strncmp(str, manufacturers[i], 4) == 0) {
            /* Check if followed by weapon type */
            const char *after = str + 4;
            for (int j = 0; weapon_types[j] != NULL; j++) {
                if (strcmp(after, weapon_types[j]) == 0) {
                    return 1;
                }
            }
        }
    }

    /* Check for shield types */
    if (strstr(str, "_shield") && !strstr(str, ".")) {
        return 1;
    }

    return 0;
}

/* Categorize strings */
typedef struct {
    char **item_types;         /* Root item types (e.g., DAD_PS) */
    size_t item_type_count;
    char **part_names;         /* Part names */
    size_t part_count;
    char **compositions;       /* Legendary compositions */
    size_t comp_count;
    char **other;             /* Other strings */
    size_t other_count;
} string_categories_t;

static void free_string_categories(string_categories_t *cat) {
    if (!cat) return;

    if (cat->item_types) {
        for (size_t i = 0; i < cat->item_type_count; i++) {
            free(cat->item_types[i]);
        }
        free(cat->item_types);
    }

    if (cat->part_names) {
        for (size_t i = 0; i < cat->part_count; i++) {
            free(cat->part_names[i]);
        }
        free(cat->part_names);
    }

    if (cat->compositions) {
        for (size_t i = 0; i < cat->comp_count; i++) {
            free(cat->compositions[i]);
        }
        free(cat->compositions);
    }

    if (cat->other) {
        for (size_t i = 0; i < cat->other_count; i++) {
            free(cat->other[i]);
        }
        free(cat->other);
    }
}

static string_categories_t categorize_strings(const ncs_file_t *ncs) {
    string_categories_t cat = {0};

    /* Allocate arrays */
    cat.item_types = calloc(1000, sizeof(char *));
    cat.part_names = calloc(20000, sizeof(char *));
    cat.compositions = calloc(5000, sizeof(char *));
    cat.other = calloc(ncs->strings.count, sizeof(char *));

    for (size_t i = 0; i < ncs->strings.count; i++) {
        const char *str = ncs->strings.strings[i];
        if (!str || strlen(str) == 0) continue;

        if (is_item_type(str)) {
            cat.item_types[cat.item_type_count++] = strdup(str);
        } else if (strncmp(str, "comp_", 5) == 0) {
            cat.compositions[cat.comp_count++] = strdup(str);
        } else if (is_part_name(str)) {
            cat.part_names[cat.part_count++] = strdup(str);
        } else {
            cat.other[cat.other_count++] = strdup(str);
        }
    }

    return cat;
}

void ncs_analyze_parts(const ncs_file_t *ncs) {
    if (!ncs || !ncs->strings.strings) return;

    printf("\n=== Part Name Analysis ===\n");

    string_categories_t cat = categorize_strings(ncs);

    printf("Total strings: %zu\n", ncs->strings.count);
    printf("\nCategorized strings:\n");
    printf("  Item types (root):  %zu\n", cat.item_type_count);
    printf("  Part names:         %zu\n", cat.part_count);
    printf("  Compositions:       %zu\n", cat.comp_count);
    printf("  Other strings:      %zu\n", cat.other_count);

    /* Show sample item types */
    if (cat.item_type_count > 0) {
        printf("\nSample Item Types (first 20):\n");
        size_t show = cat.item_type_count < 20 ? cat.item_type_count : 20;
        for (size_t i = 0; i < show; i++) {
            printf("  %s\n", cat.item_types[i]);
        }
    }

    /* Show sample part names */
    if (cat.part_count > 0) {
        printf("\nSample Part Names (first 30):\n");
        size_t show = cat.part_count < 30 ? cat.part_count : 30;
        for (size_t i = 0; i < show; i++) {
            printf("  %s\n", cat.part_names[i]);
        }
        if (cat.part_count > 30) {
            printf("  ... (%zu more part names)\n", cat.part_count - 30);
        }
    }

    /* Show sample compositions */
    if (cat.comp_count > 0) {
        printf("\nSample Compositions (first 20):\n");
        size_t show = cat.comp_count < 20 ? cat.comp_count : 20;
        for (size_t i = 0; i < show; i++) {
            printf("  %s\n", cat.compositions[i]);
        }
        if (cat.comp_count > 20) {
            printf("  ... (%zu more compositions)\n", cat.comp_count - 20);
        }
    }

    free_string_categories(&cat);
}

/* Count unique parts by manufacturer */
void ncs_count_parts_by_manufacturer(const ncs_file_t *ncs) {
    if (!ncs || !ncs->strings.strings) return;

    printf("\n=== Parts by Manufacturer ===\n");

    const char *manufacturers[] = {
        "BOR", "DAD", "JAK", "MAL", "ORD", "TED", "TOR", "VLA", NULL
    };

    size_t manu_counts[8] = {0};
    size_t part_counts[8] = {0};

    for (size_t i = 0; i < ncs->strings.count; i++) {
        const char *str = ncs->strings.strings[i];
        if (!str || strlen(str) < 4) continue;

        for (int m = 0; manufacturers[m] != NULL; m++) {
            char prefix[5];
            snprintf(prefix, sizeof(prefix), "%s_", manufacturers[m]);

            if (strncmp(str, prefix, 4) == 0) {
                if (is_part_name(str)) {
                    part_counts[m]++;
                }
                manu_counts[m]++;
                break;
            }
        }
    }

    for (int m = 0; manufacturers[m] != NULL; m++) {
        if (manu_counts[m] > 0) {
            printf("  %-4s: %4zu total entries, %4zu parts\n",
                   manufacturers[m], manu_counts[m], part_counts[m]);
        }
    }
}
