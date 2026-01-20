/* Type table parser for NCS binary sections */

#include "ncs.h"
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

/* Parse type table from bit reader */
int ncs_parse_type_table(ncs_bit_reader_t *reader, const char *format_code,
                         ncs_type_table_t *table) {
    if (!reader || !format_code || !table) {
        return -1;
    }

    size_t code_count = strlen(format_code);
    if (code_count == 0 || code_count > 64) {
        return -1;
    }

    /* Read type index count (16 bits) */
    if (!ncs_bit_reader_has_bits(reader, 16)) {
        return -1;
    }
    uint32_t type_count = ncs_bit_reader_read(reader, 16);

    if (type_count == 0 || type_count > 65535) {
        return -1;
    }

    /* Allocate type entries */
    table->entries = calloc(type_count, sizeof(ncs_type_entry_t));
    if (!table->entries) {
        return -1;
    }
    table->count = type_count;
    table->code_count = code_count;

    /* Read bit matrix: type_count rows × code_count columns */
    for (size_t row = 0; row < type_count; row++) {
        uint64_t mask = 0;

        /* Check we have enough bits for this row */
        if (!ncs_bit_reader_has_bits(reader, (int)code_count)) {
            ncs_free_type_table(table);
            return -1;
        }

        /* Read one bit per column */
        for (size_t col = 0; col < code_count; col++) {
            if (ncs_bit_reader_read_bit(reader)) {
                mask |= (1ULL << col);
            }
        }
        table->entries[row].code_mask = mask;

        /* Read flags byte (contains kind and has_self_key) */
        if (!ncs_bit_reader_has_bits(reader, 8)) {
            ncs_free_type_table(table);
            return -1;
        }
        table->entries[row].flags = (uint8_t)ncs_bit_reader_read(reader, 8);
    }

    return 0;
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

    /* Has self key if kind is STRUCT or if flag bit 0x80 is set */
    return (kind == NCS_KIND_STRUCT) || ((flags & 0x80) != 0);
}
