#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Build actual object tree from tag hierarchy */

typedef struct ncs_node {
    ncs_tag_type_t tag_type;
    size_t tag_offset;

    /* Decoded data based on tag type */
    union {
        struct { uint32_t index; char *string; } tag_a;
        struct { uint32_t value; } tag_b;
        struct { uint32_t u32_val; float f32_val; } tag_c;
        struct { uint32_t index; } tag_i;
        struct { uint8_t serial_index; /* + 27 more bytes */ } tag_f;
    } data;

    /* Tree structure */
    struct ncs_node **children;
    size_t child_count;
    size_t child_capacity;
} ncs_node_t;

/* Read helpers */
static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

static ncs_node_t *create_node(ncs_tag_type_t type, size_t offset) {
    ncs_node_t *node = calloc(1, sizeof(ncs_node_t));
    if (!node) return NULL;

    node->tag_type = type;
    node->tag_offset = offset;
    node->child_capacity = 8;
    node->children = malloc(sizeof(ncs_node_t*) * node->child_capacity);

    return node;
}

static void add_child(ncs_node_t *parent, ncs_node_t *child) {
    if (!parent || !child) return;

    if (parent->child_count >= parent->child_capacity) {
        parent->child_capacity *= 2;
        parent->children = realloc(parent->children,
                                  sizeof(ncs_node_t*) * parent->child_capacity);
    }

    parent->children[parent->child_count++] = child;
}

static void free_node(ncs_node_t *node) {
    if (!node) return;

    for (size_t i = 0; i < node->child_count; i++) {
        free_node(node->children[i]);
    }

    free(node->children);
    free(node);
}

/* Build tree by parsing tag hierarchy */
static ncs_node_t *build_tree_recursive(const ncs_file_t *ncs, size_t *tag_index) {
    if (!ncs || *tag_index >= ncs->binary.tag_count) return NULL;

    ncs_tag_t *tag = &ncs->binary.tags[*tag_index];
    ncs_node_t *node = create_node(tag->type, tag->offset);

    uint8_t *data = ncs->data;
    size_t pos = tag->offset;

    /* Decode tag data */
    switch (tag->type) {
        case TAG_A:
            if (pos + 6 <= ncs->size) {
                uint8_t idx = data[pos + 5];
                node->data.tag_a.index = idx;
                if (idx < ncs->strings.count) {
                    node->data.tag_a.string = ncs->strings.strings[idx];
                }
            }
            (*tag_index)++;
            break;

        case TAG_B:
            if (pos + 5 <= ncs->size) {
                node->data.tag_b.value = read_u32_le(data, pos + 1);
            }
            (*tag_index)++;
            break;

        case TAG_C:
            if (pos + 5 <= ncs->size) {
                node->data.tag_c.u32_val = read_u32_le(data, pos + 1);
                memcpy(&node->data.tag_c.f32_val, &node->data.tag_c.u32_val, 4);
            }
            (*tag_index)++;
            break;

        case TAG_F:
            if (pos + 28 <= ncs->size) {
                node->data.tag_f.serial_index = data[pos + 27];
            }
            (*tag_index)++;
            break;

        case TAG_I:
            if (pos + 5 <= ncs->size) {
                node->data.tag_i.index = read_u32_le(data, pos + 1);
            }
            (*tag_index)++;
            break;

        case TAG_E:
        case TAG_H:
        case TAG_J:
            /* Container tags - parse children until we hit TAG_L */
            (*tag_index)++;
            while (*tag_index < ncs->binary.tag_count) {
                ncs_tag_t *next_tag = &ncs->binary.tags[*tag_index];

                if (next_tag->type == TAG_L) {
                    (*tag_index)++; /* consume the TAG_L */
                    break;
                }

                ncs_node_t *child = build_tree_recursive(ncs, tag_index);
                if (child) {
                    add_child(node, child);
                }
            }
            break;

        case TAG_L:
            /* Should never hit this - TAG_L is consumed by parent */
            (*tag_index)++;
            break;

        default:
            (*tag_index)++;
            break;
    }

    return node;
}

/* Print tree structure */
static void print_tree(const ncs_node_t *node, int depth) {
    if (!node) return;

    for (int i = 0; i < depth; i++) printf("  ");

    switch (node->tag_type) {
        case TAG_A:
            printf("TAG_A: \"%s\" (index=%u)\n",
                   node->data.tag_a.string ? node->data.tag_a.string : "?",
                   node->data.tag_a.index);
            break;
        case TAG_B:
            printf("TAG_B: %u (0x%08x)\n",
                   node->data.tag_b.value, node->data.tag_b.value);
            break;
        case TAG_C:
            printf("TAG_C: %u / %f\n",
                   node->data.tag_c.u32_val, node->data.tag_c.f32_val);
            break;
        case TAG_F:
            printf("TAG_F: serial=%u\n", node->data.tag_f.serial_index);
            break;
        case TAG_I:
            printf("TAG_I: index=%u\n", node->data.tag_i.index);
            break;
        case TAG_E:
            printf("TAG_E (list) [\n");
            break;
        case TAG_H:
            printf("TAG_H (object) {\n");
            break;
        case TAG_J:
            printf("TAG_J (nested) {\n");
            break;
        case TAG_L:
            printf("TAG_L (end)\n");
            break;
        default:
            printf("Unknown tag\n");
            break;
    }

    /* Print children */
    for (size_t i = 0; i < node->child_count; i++) {
        print_tree(node->children[i], depth + 1);
    }

    /* Closing bracket for containers */
    if (node->tag_type == TAG_E || node->tag_type == TAG_H || node->tag_type == TAG_J) {
        for (int i = 0; i < depth; i++) printf("  ");
        printf("}\n");
    }
}

void ncs_build_object_tree(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->binary.tag_count == 0) return;

    printf("\n=== Building Object Tree ===\n");
    printf("Reconstructing hierarchical structure from %zu tags...\n\n",
           ncs->binary.tag_count);

    size_t tag_index = 0;
    int object_count = 0;

    /* Parse top-level objects */
    while (tag_index < ncs->binary.tag_count && object_count < 10) {
        ncs_node_t *root = build_tree_recursive(ncs, &tag_index);

        if (root) {
            printf("=== Object %d ===\n", object_count + 1);
            print_tree(root, 0);
            printf("\n");
            free_node(root);
            object_count++;
        }
    }

    if (tag_index < ncs->binary.tag_count) {
        printf("... (%zu more tags remain)\n", ncs->binary.tag_count - tag_index);
    }
}
