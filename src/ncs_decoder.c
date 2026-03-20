/* NCS binary section decoder */

#define _POSIX_C_SOURCE 200809L

#include "ncs.h"
#include "ncs_internal.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Forward declaration: free node contents without freeing the node itself */
static void ncs_cleanup_node(ncs_node_t *node);

/* String lookup helper (public API) */
const char *ncs_get_string(const ncs_file_t *ncs, uint32_t index) {
    if (!ncs || index >= ncs->strings.count) {
        return NULL;
    }
    return ncs->strings.strings[index];
}

/* Internal string read via abstract bit reader */
static const char *read_string_impl(ncs_bit_read_if_t *rif,
                                     const ncs_string_table_t *strings) {
    uint32_t idx = rif->read_index(rif->ctx, strings->count);
    if (idx >= strings->count) return NULL;
    return strings->strings[idx];
}

/* Parse asset path from TypeName'value' format (FSoftObjectPath style) */
int ncs_parse_asset_path(const char *str, ncs_asset_path_t *path) {
    if (!str || !path) {
        return -1;
    }

    path->type_name = NULL;
    path->path = NULL;

    const char *quote = strchr(str, '\'');
    if (!quote) {
        return -1;
    }

    size_t len = strlen(str);
    if (len < 3 || str[len - 1] != '\'') {
        return -1;
    }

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

    size_t path_len = len - type_len - 2;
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

static int is_asset_path(const char *str) {
    if (!str) return 0;

    const char *quote = strchr(str, '\'');
    if (!quote) return 0;

    size_t len = strlen(str);
    if (len < 3) return 0;

    return (quote > str) && (str[len - 1] == '\'');
}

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

/* --- Internal decode implementations using abstract bit reader --- */

int ncs_decode_value_impl(ncs_bit_read_if_t *rif,
                           const ncs_string_table_t *strings,
                           ncs_node_t *node) {
    if (!rif || !strings || !node) {
        return -1;
    }

    const char *value = read_string_impl(rif, strings);
    if (!value) {
        return -1;
    }

    if (is_asset_path(value)) {
        if (ncs_parse_asset_path(value, &node->value.asset) == 0) {
            node->value_flags |= NCS_VFLAG_ASSET;
            return 0;
        }
    }

    if (is_loctext_hash(value)) {
        node->value_flags |= NCS_VFLAG_LOCTEXT;
    }

    if (strlen(value) == 0) {
        node->value_flags |= NCS_VFLAG_EMPTY;
    }

    node->value.string = strdup(value);
    if (!node->value.string) {
        return -1;
    }

    return 0;
}

int ncs_decode_array_impl(ncs_bit_read_if_t *rif,
                           const ncs_string_table_t *strings,
                           const ncs_type_table_t *types,
                           ncs_node_t *node) {
    if (!rif || !strings || !types || !node) {
        return -1;
    }

    size_t capacity = 16;
    size_t count = 0;
    ncs_node_t *elements = calloc(capacity, sizeof(ncs_node_t));
    if (!elements) {
        return -1;
    }

    while (rif->has_bits(rif->ctx, 1) && rif->read_bit(rif->ctx)) {
        ncs_node_t *child = ncs_decode_node_impl(rif, strings, types);
        if (!child) {
            for (size_t i = 0; i < count; i++) {
                ncs_cleanup_node(&elements[i]);
            }
            free(elements);
            return -1;
        }

        if (count >= capacity) {
            capacity *= 2;
            ncs_node_t *new_elements = realloc(elements, capacity * sizeof(ncs_node_t));
            if (!new_elements) {
                ncs_free_node(child);
                for (size_t i = 0; i < count; i++) {
                    ncs_cleanup_node(&elements[i]);
                }
                free(elements);
                return -1;
            }
            elements = new_elements;
        }

        elements[count] = *child;
        free(child);
        count++;
    }

    node->value.array.elements = elements;
    node->value.array.count = count;
    return 0;
}

int ncs_decode_struct_impl(ncs_bit_read_if_t *rif,
                            const ncs_string_table_t *strings,
                            const ncs_type_table_t *types,
                            ncs_node_t *node) {
    if (!rif || !strings || !types || !node) {
        return -1;
    }

    size_t capacity = 16;
    size_t count = 0;
    ncs_entry_t *entries = calloc(capacity, sizeof(ncs_entry_t));
    if (!entries) {
        return -1;
    }

    while (rif->has_bits(rif->ctx, 1) && rif->read_bit(rif->ctx)) {
        const char *key = read_string_impl(rif, strings);
        if (!key) {
            for (size_t i = 0; i < count; i++) {
                ncs_free_entry(&entries[i]);
            }
            free(entries);
            return -1;
        }

        ncs_node_t *child = ncs_decode_node_impl(rif, strings, types);
        if (!child) {
            for (size_t i = 0; i < count; i++) {
                ncs_free_entry(&entries[i]);
            }
            free(entries);
            return -1;
        }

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

ncs_node_t *ncs_decode_node_impl(ncs_bit_read_if_t *rif,
                                  const ncs_string_table_t *strings,
                                  const ncs_type_table_t *types) {
    if (!rif || !strings || !types) {
        return NULL;
    }

    int type_bits = ncs_bits_required(types->count);
    if (!rif->has_bits(rif->ctx, type_bits)) {
        return NULL;
    }

    uint32_t type_index = rif->read_bits(rif->ctx, type_bits);
    if (type_index >= types->count) {
        return NULL;
    }

    uint8_t flags = types->entries[type_index].flags;
    ncs_kind_t kind = flags & 0x03;
    int has_self_key = ncs_type_has_self_key(types, (uint8_t)type_index);

    ncs_node_t *node = calloc(1, sizeof(ncs_node_t));
    if (!node) {
        return NULL;
    }
    node->kind = kind;
    node->type_index = (uint8_t)type_index;
    node->value_flags = NCS_VFLAG_NONE;

    if (has_self_key) {
        const char *self_key = read_string_impl(rif, strings);
        if (self_key && kind == NCS_KIND_STRUCT) {
            node->value.object.self_key = strdup(self_key);
        }
    }

    int result = 0;
    switch (kind) {
        case NCS_KIND_NULL:
            break;

        case NCS_KIND_VALUE:
            result = ncs_decode_value_impl(rif, strings, node);
            break;

        case NCS_KIND_ARRAY:
            result = ncs_decode_array_impl(rif, strings, types, node);
            break;

        case NCS_KIND_STRUCT:
            result = ncs_decode_struct_impl(rif, strings, types, node);
            break;
    }

    if (result < 0) {
        ncs_free_node(node);
        return NULL;
    }

    return node;
}

int ncs_parse_entry_impl(ncs_bit_read_if_t *rif,
                          const ncs_string_table_t *strings,
                          const ncs_type_table_t *types,
                          ncs_entry_t *entry) {
    if (!rif || !strings || !types || !entry) {
        return -1;
    }

    memset(entry, 0, sizeof(ncs_entry_t));

    if (!rif->has_bits(rif->ctx, 2)) {
        return -1;
    }

    uint32_t opcode = rif->read_bits(rif->ctx, 2);
    entry->opcode = (ncs_opcode_t)opcode;

    if (opcode == NCS_OP_END) {
        return 0;
    }

    const char *key = read_string_impl(rif, strings);
    if (!key) {
        return -1;
    }
    entry->key = strdup(key);
    if (!entry->key) {
        return -1;
    }

    switch (entry->opcode) {
        case NCS_OP_NULL:
            entry->node = NULL;
            break;

        case NCS_OP_NODE:
            entry->node = ncs_decode_node_impl(rif, strings, types);
            if (!entry->node) {
                free(entry->key);
                entry->key = NULL;
                return -1;
            }
            break;

        case NCS_OP_REF: {
            entry->node = calloc(1, sizeof(ncs_node_t));
            if (!entry->node) {
                free(entry->key);
                entry->key = NULL;
                return -1;
            }
            entry->node->kind = NCS_KIND_VALUE;
            const char *ref_str = read_string_impl(rif, strings);
            if (ref_str) {
                entry->node->value.string = strdup(ref_str);
            }
            break;
        }

        default:
            free(entry->key);
            entry->key = NULL;
            return -1;
    }

    return 1;
}

int ncs_parse_record_impl(ncs_bit_read_if_t *rif,
                           const ncs_string_table_t *strings,
                           const ncs_type_table_t *types,
                           ncs_record_t *record) {
    if (!rif || !strings || !types || !record) {
        return -1;
    }

    size_t capacity = 32;
    record->entries = calloc(capacity, sizeof(ncs_entry_t));
    if (!record->entries) {
        return -1;
    }
    record->count = 0;

    while (1) {
        ncs_entry_t entry = {0};
        int result = ncs_parse_entry_impl(rif, strings, types, &entry);

        if (result < 0) {
            ncs_free_record(record);
            return -1;
        }

        if (result == 0) {
            break;
        }

        if (record->count >= capacity) {
            capacity *= 2;
            ncs_entry_t *new_entries = realloc(record->entries,
                                               capacity * sizeof(ncs_entry_t));
            if (!new_entries) {
                ncs_free_entry(&entry);
                ncs_free_record(record);
                return -1;
            }
            record->entries = new_entries;
        }

        record->entries[record->count++] = entry;
    }

    return 0;
}

/* --- Public API wrappers (unchanged signatures) --- */

int ncs_decode_value(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     ncs_node_t *node) {
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(reader);
    return ncs_decode_value_impl(&rif, &ncs->strings, node);
}

int ncs_decode_array(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     const ncs_type_table_t *types, ncs_node_t *node) {
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(reader);
    return ncs_decode_array_impl(&rif, &ncs->strings, types, node);
}

int ncs_decode_struct(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                      const ncs_type_table_t *types, ncs_node_t *node) {
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(reader);
    return ncs_decode_struct_impl(&rif, &ncs->strings, types, node);
}

ncs_node_t *ncs_decode_node(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                            const ncs_type_table_t *types) {
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(reader);
    return ncs_decode_node_impl(&rif, &ncs->strings, types);
}

int ncs_parse_entry(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                    const ncs_type_table_t *types, ncs_entry_t *entry) {
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(reader);
    return ncs_parse_entry_impl(&rif, &ncs->strings, types, entry);
}

int ncs_parse_record(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     const ncs_type_table_t *types, ncs_record_t *record) {
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(reader);
    return ncs_parse_record_impl(&rif, &ncs->strings, types, record);
}

int ncs_decode_data(ncs_file_t *ncs, ncs_data_t *data) {
    if (!ncs || !data || !ncs->header.format_code) {
        return -1;
    }

    memset(data, 0, sizeof(ncs_data_t));

    if (ncs->header.binary_offset == 0 || ncs->header.binary_offset >= ncs->size) {
        fprintf(stderr, "Invalid binary section offset\n");
        return -1;
    }

    ncs_bit_reader_t reader;
    ncs_bit_reader_init(&reader,
                        ncs->data + ncs->header.binary_offset,
                        ncs->size - ncs->header.binary_offset);

    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(&reader);

    if (ncs_parse_type_table_impl(&rif, ncs->header.format_code, &data->types) < 0) {
        fprintf(stderr, "Failed to parse type table\n");
        return -1;
    }

    size_t capacity = 64;
    data->records = calloc(capacity, sizeof(ncs_record_t));
    if (!data->records) {
        ncs_free_type_table(&data->types);
        return -1;
    }
    data->count = 0;

    while (rif.has_bits(rif.ctx, 2)) {
        ncs_record_t record = {0};
        if (ncs_parse_record_impl(&rif, &ncs->strings, &data->types, &record) < 0) {
            ncs_free_data(data);
            return -1;
        }

        if (record.count == 0) {
            free(record.entries);
            continue;
        }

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
    }

    return 0;
}

/* --- Memory management (unchanged) --- */

void ncs_free_entries(ncs_entry_t *entries, size_t count) {
    if (!entries) return;

    for (size_t i = 0; i < count; i++) {
        ncs_free_entry(&entries[i]);
    }
    free(entries);
}

static void ncs_cleanup_node(ncs_node_t *node) {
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
                    ncs_cleanup_node(&node->value.array.elements[i]);
                }
                free(node->value.array.elements);
            }
            break;

        case NCS_KIND_STRUCT:
            free(node->value.object.self_key);
            ncs_free_entries(node->value.object.entries, node->value.object.count);
            break;

        default:
            break;
    }
}

void ncs_free_node(ncs_node_t *node) {
    if (!node) return;
    ncs_cleanup_node(node);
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

    ncs_free_entries(entry->dep_entries, entry->dep_count);
    entry->dep_entries = NULL;
    entry->dep_count = 0;
}

void ncs_free_record(ncs_record_t *record) {
    if (!record) return;

    ncs_free_entries(record->entries, record->count);
    record->entries = NULL;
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
