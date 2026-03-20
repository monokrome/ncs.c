/* Type table parser for NCS binary sections */

#include "ncs.h"
#include "ncs_internal.h"
#include <stdlib.h>
#include <string.h>

/*
 * The type table maps type indices to their properties.
 * Format code (e.g., "abcehijl") defines columns in a bit matrix.
 * Each row represents a type index; bits indicate which codes it supports.
 *
 * Row flags encode:
 *   Bits 0-1: kind (0=null, 1=value, 2=array, 3=struct)
 *   Bit 7: has_self_key flag
 */

/* Internal implementation using abstract bit reader */
int ncs_parse_type_table_impl(ncs_bit_read_if_t *rif, const char *format_code,
                               ncs_type_table_t *table) {
    if (!rif || !format_code || !table) {
        return -1;
    }

    size_t code_count = strlen(format_code);
    if (code_count == 0 || code_count > 64) {
        return -1;
    }

    if (!rif->has_bits(rif->ctx, 16)) {
        return -1;
    }
    uint32_t type_count = rif->read_bits(rif->ctx, 16);

    if (type_count == 0 || type_count > 65535) {
        return -1;
    }

    table->entries = calloc(type_count, sizeof(ncs_type_entry_t));
    if (!table->entries) {
        return -1;
    }
    table->count = type_count;
    table->code_count = code_count;

    for (size_t row = 0; row < type_count; row++) {
        uint64_t mask = 0;

        if (!rif->has_bits(rif->ctx, (int)code_count)) {
            ncs_free_type_table(table);
            return -1;
        }

        for (size_t col = 0; col < code_count; col++) {
            if (rif->read_bit(rif->ctx)) {
                mask |= (1ULL << col);
            }
        }
        table->entries[row].code_mask = mask;

        if (!rif->has_bits(rif->ctx, 8)) {
            ncs_free_type_table(table);
            return -1;
        }
        table->entries[row].flags = (uint8_t)rif->read_bits(rif->ctx, 8);
    }

    return 0;
}

/* Public API wrapper (unchanged signature) */
int ncs_parse_type_table(ncs_bit_reader_t *reader, const char *format_code,
                         ncs_type_table_t *table) {
    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(reader);
    return ncs_parse_type_table_impl(&rif, format_code, table);
}

/* Free type table */
void ncs_free_type_table(ncs_type_table_t *table) {
    if (!table) return;

    if (table->entries) {
        free(table->entries);
        table->entries = NULL;
    }
    table->count = 0;
    table->code_count = 0;
}

/* Check if type has self key */
int ncs_type_has_self_key(const ncs_type_table_t *table, uint8_t type_index) {
    if (!table || type_index >= table->count) {
        return 0;
    }

    uint8_t flags = table->entries[type_index].flags;
    ncs_kind_t kind = flags & 0x03;

    return (kind == NCS_KIND_STRUCT) || ((flags & 0x80) != 0);
}
