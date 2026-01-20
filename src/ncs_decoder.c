/* NCS binary section decoder */

#define _POSIX_C_SOURCE 200809L

#include "ncs.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* String lookup helper */
const char *ncs_get_string(const ncs_file_t *ncs, uint32_t index) {
    if (!ncs || index >= ncs->strings.count) {
        return NULL;
    }
    return ncs->strings.strings[index];
}

/* Read string index and return the string */
static const char *read_string(ncs_bit_reader_t *reader, const ncs_file_t *ncs) {
    uint32_t idx = ncs_bit_reader_read_index(reader, ncs->strings.count);
    return ncs_get_string(ncs, idx);
}

/* Parse asset path from TypeName'value' format (FSoftObjectPath style) */
int ncs_parse_asset_path(const char *str, ncs_asset_path_t *path) {
    if (!str || !path) {
        return -1;
    }

    /* Initialize output */
    path->type_name = NULL;
    path->path = NULL;

    /* Find opening quote */
    const char *quote = strchr(str, '\'');
    if (!quote) {
        return -1;
    }

    /* Check for closing quote */
    size_t len = strlen(str);
    if (len < 3 || str[len - 1] != '\'') {
        return -1;
    }

    /* Extract type name (before quote) */
    size_t type_len = quote - str;
    if (type_len == 0) {
        return -1;
    }

    path->type_name = malloc(type_len + 1);
    if (!path->type_name) {
        return -1;
    }
    memcpy(path->type_name, str, type_len);
    path->type_name[type_len] = '\0';

    /* Extract path (between quotes) */
    size_t path_len = len - type_len - 2;  /* -2 for both quotes */
    path->path = malloc(path_len + 1);
    if (!path->path) {
        free(path->type_name);
        path->type_name = NULL;
        return -1;
    }
    memcpy(path->path, quote + 1, path_len);
    path->path[path_len] = '\0';

    return 0;
}

/* Check if string looks like an asset path */
static int is_asset_path(const char *str) {
    if (!str) return 0;

    /* Must have format TypeName'...' */
    const char *quote = strchr(str, '\'');
    if (!quote) return 0;

    size_t len = strlen(str);
    if (len < 3) return 0;

    return (quote > str) && (str[len - 1] == '\'');
}

/* Check if string looks like a localization hash (32 hex chars) */
static int is_loctext_hash(const char *str) {
    if (!str) return 0;

    size_t len = strlen(str);
    if (len != 32) return 0;

    for (size_t i = 0; i < 32; i++) {
        char c = str[i];
        if (!((c >= '0' && c <= '9') ||
              (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) {
            return 0;
        }
    }
    return 1;
}

/* Decode leaf value */
int ncs_decode_value(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     ncs_node_t *node) {
    if (!reader || !ncs || !node) {
        return -1;
    }

    /* Read string index */
    const char *value = read_string(reader, ncs);
    if (!value) {
        return -1;
    }

    /* Detect value type and set appropriate flags */
    if (is_asset_path(value)) {
        /* Parse as asset reference */
        if (ncs_parse_asset_path(value, &node->value.asset) == 0) {
            node->value_flags |= NCS_VFLAG_ASSET;
            return 0;
        }
        /* Fall through to plain string if parsing fails */
    }

    if (is_loctext_hash(value)) {
        node->value_flags |= NCS_VFLAG_LOCTEXT;
    }

    if (strlen(value) == 0) {
        node->value_flags |= NCS_VFLAG_EMPTY;
    }

    /* Store as plain string */
    node->value.string = strdup(value);
    if (!node->value.string) {
        return -1;
    }

    return 0;
}

/* Decode array with sentinel-based termination */
int ncs_decode_array(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     const ncs_type_table_t *types, ncs_node_t *node) {
    if (!reader || !ncs || !types || !node) {
        return -1;
    }

    /* Dynamic array */
    size_t capacity = 16;
    size_t count = 0;
    ncs_node_t *elements = calloc(capacity, sizeof(ncs_node_t));
    if (!elements) {
        return -1;
    }

    /* Read elements until sentinel bit is 0 */
    while (ncs_bit_reader_has_bits(reader, 1) && ncs_bit_reader_read_bit(reader)) {
        ncs_node_t *child = ncs_decode_node(reader, ncs, types);
        if (!child) {
            /* Cleanup on error */
            for (size_t i = 0; i < count; i++) {
                ncs_free_node(&elements[i]);
            }
            free(elements);
            return -1;
        }

        /* Grow array if needed */
        if (count >= capacity) {
            capacity *= 2;
            ncs_node_t *new_elements = realloc(elements, capacity * sizeof(ncs_node_t));
            if (!new_elements) {
                ncs_free_node(child);
                for (size_t i = 0; i < count; i++) {
                    ncs_free_node(&elements[i]);
                }
                free(elements);
                return -1;
            }
            elements = new_elements;
        }

        /* Shallow copy - child was heap allocated */
        elements[count] = *child;
        free(child);
        count++;
    }

    node->value.array.elements = elements;
    node->value.array.count = count;
    return 0;
}

/* Decode struct/map with sentinel-based termination */
int ncs_decode_struct(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                      const ncs_type_table_t *types, ncs_node_t *node) {
    if (!reader || !ncs || !types || !node) {
        return -1;
    }

    /* Dynamic entry array */
    size_t capacity = 16;
    size_t count = 0;
    ncs_entry_t *entries = calloc(capacity, sizeof(ncs_entry_t));
    if (!entries) {
        return -1;
    }

    /* Read entries until sentinel bit is 0 */
    while (ncs_bit_reader_has_bits(reader, 1) && ncs_bit_reader_read_bit(reader)) {
        /* Read key */
        const char *key = read_string(reader, ncs);
        if (!key) {
            for (size_t i = 0; i < count; i++) {
                ncs_free_entry(&entries[i]);
            }
            free(entries);
            return -1;
        }

        /* Decode child node */
        ncs_node_t *child = ncs_decode_node(reader, ncs, types);
        if (!child) {
            for (size_t i = 0; i < count; i++) {
                ncs_free_entry(&entries[i]);
            }
            free(entries);
            return -1;
        }

        /* Grow array if needed */
        if (count >= capacity) {
            capacity *= 2;
            ncs_entry_t *new_entries = realloc(entries, capacity * sizeof(ncs_entry_t));
            if (!new_entries) {
                ncs_free_node(child);
                for (size_t i = 0; i < count; i++) {
                    ncs_free_entry(&entries[i]);
                }
                free(entries);
                return -1;
            }
            entries = new_entries;
        }

        entries[count].key = strdup(key);
        entries[count].opcode = NCS_OP_NODE;
        entries[count].node = child;
        entries[count].dep_entries = NULL;
        entries[count].dep_count = 0;
        count++;
    }

    node->value.object.entries = entries;
    node->value.object.count = count;
    return 0;
}

/* Decode a node recursively */
ncs_node_t *ncs_decode_node(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                            const ncs_type_table_t *types) {
    if (!reader || !ncs || !types) {
        return NULL;
    }

    /* Check for minimum bits needed */
    int type_bits = ncs_bits_required(types->count);
    if (!ncs_bit_reader_has_bits(reader, type_bits)) {
        return NULL;
    }

    /* 1. Read type_index */
    uint32_t type_index = ncs_bit_reader_read(reader, type_bits);
    if (type_index >= types->count) {
        return NULL;
    }

    /* 2. Get flags and kind from type table */
    uint8_t flags = types->entries[type_index].flags;
    ncs_kind_t kind = flags & 0x03;
    int has_self_key = ncs_type_has_self_key(types, (uint8_t)type_index);

    /* 3. Allocate node */
    ncs_node_t *node = calloc(1, sizeof(ncs_node_t));
    if (!node) {
        return NULL;
    }
    node->kind = kind;
    node->type_index = (uint8_t)type_index;
    node->value_flags = NCS_VFLAG_NONE;

    /* 4. Read self key if present */
    if (has_self_key) {
        const char *self_key = read_string(reader, ncs);
        if (self_key && kind == NCS_KIND_STRUCT) {
            node->value.object.self_key = strdup(self_key);
        }
    }

    /* 5. Decode based on kind */
    int result = 0;
    switch (kind) {
        case NCS_KIND_NULL:
            /* Nothing to decode */
            break;

        case NCS_KIND_VALUE:
            result = ncs_decode_value(reader, ncs, node);
            break;

        case NCS_KIND_ARRAY:
            result = ncs_decode_array(reader, ncs, types, node);
            break;

        case NCS_KIND_STRUCT:
            result = ncs_decode_struct(reader, ncs, types, node);
            break;
    }

    if (result < 0) {
        ncs_free_node(node);
        return NULL;
    }

    return node;
}

/* Parse a single entry (2-bit opcode + key + value) */
int ncs_parse_entry(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                    const ncs_type_table_t *types, ncs_entry_t *entry) {
    if (!reader || !ncs || !types || !entry) {
        return -1;
    }

    /* Initialize entry */
    memset(entry, 0, sizeof(ncs_entry_t));

    /* Check for minimum bits */
    if (!ncs_bit_reader_has_bits(reader, 2)) {
        return -1;
    }

    /* 1. Read 2-bit opcode */
    uint32_t opcode = ncs_bit_reader_read(reader, 2);
    entry->opcode = (ncs_opcode_t)opcode;

    /* NCS_OP_END terminates the section */
    if (opcode == NCS_OP_END) {
        return 0;
    }

    /* 2. Read key string */
    const char *key = read_string(reader, ncs);
    if (!key) {
        return -1;
    }
    entry->key = strdup(key);
    if (!entry->key) {
        return -1;
    }

    /* 3. Handle based on opcode */
    switch (entry->opcode) {
        case NCS_OP_NULL:
            entry->node = NULL;
            break;

        case NCS_OP_NODE:
            entry->node = ncs_decode_node(reader, ncs, types);
            if (!entry->node) {
                free(entry->key);
                entry->key = NULL;
                return -1;
            }
            break;

        case NCS_OP_REF:
            /* Reference - read as string value */
            entry->node = calloc(1, sizeof(ncs_node_t));
            if (!entry->node) {
                free(entry->key);
                entry->key = NULL;
                return -1;
            }
            entry->node->kind = NCS_KIND_VALUE;
            const char *ref_str = read_string(reader, ncs);
            if (ref_str) {
                entry->node->value.string = strdup(ref_str);
            }
            break;

        default:
            free(entry->key);
            entry->key = NULL;
            return -1;
    }

    return 1;  /* Entry parsed successfully */
}

/* Decode all NCS data */
int ncs_decode_data(ncs_file_t *ncs, ncs_data_t *data) {
    if (!ncs || !data || !ncs->header.format_code) {
        return -1;
    }

    /* Initialize output */
    memset(data, 0, sizeof(ncs_data_t));

    /* Set up bit reader for binary section */
    if (ncs->header.binary_offset == 0 || ncs->header.binary_offset >= ncs->size) {
        fprintf(stderr, "Invalid binary section offset\n");
        return -1;
    }

    ncs_bit_reader_t reader;
    ncs_bit_reader_init(&reader,
                        ncs->data + ncs->header.binary_offset,
                        ncs->size - ncs->header.binary_offset);

    /* Parse type table first */
    if (ncs_parse_type_table(&reader, ncs->header.format_code, &data->types) < 0) {
        fprintf(stderr, "Failed to parse type table\n");
        return -1;
    }

    /* Parse records */
    size_t capacity = 64;
    data->records = calloc(capacity, sizeof(ncs_record_t));
    if (!data->records) {
        ncs_free_type_table(&data->types);
        return -1;
    }
    data->count = 0;

    while (ncs_bit_reader_has_bits(&reader, 2)) {
        ncs_record_t record = {0};
        size_t entry_capacity = 32;
        record.entries = calloc(entry_capacity, sizeof(ncs_entry_t));
        if (!record.entries) {
            ncs_free_data(data);
            return -1;
        }
        record.count = 0;

        /* Parse entries until NCS_OP_END */
        while (1) {
            ncs_entry_t entry = {0};
            int result = ncs_parse_entry(&reader, ncs, &data->types, &entry);

            if (result < 0) {
                /* Error - cleanup */
                ncs_free_record(&record);
                ncs_free_data(data);
                return -1;
            }

            if (result == 0) {
                /* End of record */
                break;
            }

            /* Grow if needed */
            if (record.count >= entry_capacity) {
                entry_capacity *= 2;
                ncs_entry_t *new_entries = realloc(record.entries,
                                                   entry_capacity * sizeof(ncs_entry_t));
                if (!new_entries) {
                    ncs_free_entry(&entry);
                    ncs_free_record(&record);
                    ncs_free_data(data);
                    return -1;
                }
                record.entries = new_entries;
            }

            record.entries[record.count++] = entry;
        }

        /* Only add non-empty records */
        if (record.count > 0) {
            /* Grow records array if needed */
            if (data->count >= capacity) {
                capacity *= 2;
                ncs_record_t *new_records = realloc(data->records,
                                                    capacity * sizeof(ncs_record_t));
                if (!new_records) {
                    ncs_free_record(&record);
                    ncs_free_data(data);
                    return -1;
                }
                data->records = new_records;
            }

            data->records[data->count++] = record;
        } else {
            free(record.entries);
        }
    }

    return 0;
}

/* Memory management functions */

void ncs_free_node(ncs_node_t *node) {
    if (!node) return;

    switch (node->kind) {
        case NCS_KIND_VALUE:
            if (node->value_flags & NCS_VFLAG_ASSET) {
                free(node->value.asset.type_name);
                free(node->value.asset.path);
            } else {
                free(node->value.string);
            }
            break;

        case NCS_KIND_ARRAY:
            if (node->value.array.elements) {
                for (size_t i = 0; i < node->value.array.count; i++) {
                    /* Elements are stored inline, not as pointers */
                    ncs_node_t *elem = &node->value.array.elements[i];
                    /* Recursively free contents but not the element itself */
                    switch (elem->kind) {
                        case NCS_KIND_VALUE:
                            if (elem->value_flags & NCS_VFLAG_ASSET) {
                                free(elem->value.asset.type_name);
                                free(elem->value.asset.path);
                            } else {
                                free(elem->value.string);
                            }
                            break;
                        case NCS_KIND_ARRAY:
                        case NCS_KIND_STRUCT:
                            /* Recursive - need to handle properly */
                            ncs_free_node(elem);
                            break;
                        default:
                            break;
                    }
                }
                free(node->value.array.elements);
            }
            break;

        case NCS_KIND_STRUCT:
            free(node->value.object.self_key);
            if (node->value.object.entries) {
                for (size_t i = 0; i < node->value.object.count; i++) {
                    ncs_free_entry(&node->value.object.entries[i]);
                }
                free(node->value.object.entries);
            }
            break;

        default:
            break;
    }

    free(node);
}

void ncs_free_entry(ncs_entry_t *entry) {
    if (!entry) return;

    free(entry->key);
    entry->key = NULL;

    if (entry->node) {
        ncs_free_node(entry->node);
        entry->node = NULL;
    }

    if (entry->dep_entries) {
        for (size_t i = 0; i < entry->dep_count; i++) {
            ncs_free_entry(&entry->dep_entries[i]);
        }
        free(entry->dep_entries);
        entry->dep_entries = NULL;
    }
    entry->dep_count = 0;
}

void ncs_free_record(ncs_record_t *record) {
    if (!record) return;

    if (record->entries) {
        for (size_t i = 0; i < record->count; i++) {
            ncs_free_entry(&record->entries[i]);
        }
        free(record->entries);
        record->entries = NULL;
    }
    record->count = 0;
}

void ncs_free_data(ncs_data_t *data) {
    if (!data) return;

    if (data->records) {
        for (size_t i = 0; i < data->count; i++) {
            ncs_free_record(&data->records[i]);
        }
        free(data->records);
        data->records = NULL;
    }
    data->count = 0;

    ncs_free_type_table(&data->types);
}
