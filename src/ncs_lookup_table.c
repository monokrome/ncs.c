/* Lookup table parsing and search functions for NCS files
 *
 * The lookup table appears at the start of the binary section in some NCS files.
 * It maps field hash values (shifted right by 8 bits) to internal indices.
 *
 * Structure:
 * - Location: Start of binary section (immediately after string table)
 * - Format: Array of uint32 values (little-endian)
 * - Entry count: Variable (detected by finding first TAG marker)
 *
 * Field hash resolution:
 * 1. Take field hash from TAG_A (e.g., 0x69035000)
 * 2. Shift right by 8 bits: 0x69035000 >> 8 = 0x00690350
 * 3. Search for 0x00690350 in lookup table
 * 4. Use table index to resolve field name (formula TBD)
 */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Read u32 little-endian from data */
static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

/* Check if a byte is a valid TAG type marker */
static int is_tag_marker(uint8_t byte) {
    return (byte == 0x61 || /* TAG_A */
            byte == 0x62 || /* TAG_B */
            byte == 0x63 || /* TAG_C */
            byte == 0x65 || /* TAG_E */
            byte == 0x68 || /* TAG_H */
            byte == 0x69 || /* TAG_I */
            byte == 0x6a || /* TAG_J */
            byte == 0x6c || /* TAG_L */
            byte == 0x78);  /* TAG_X */
}

/* Detect the size of the lookup table by finding where TAG data begins */
static size_t detect_lookup_table_size(const ncs_file_t *ncs) {
    size_t offset = ncs->header.binary_offset;
    size_t max_offset = ncs->header.binary_offset + 2000; /* Reasonable limit */

    if (max_offset > ncs->size) {
        max_offset = ncs->size;
    }

    /* Look for patterns that indicate end of lookup table:
     * - A sequence of bytes that look like TAG structures
     * - Less structured/random-looking data
     */
    size_t entry_count = 0;

    while (offset + 4 <= max_offset) {
        /* Read potential table entry */
        uint32_t value = read_u32_le(ncs->data, offset);

        /* Check if next few bytes look like TAG data instead of table entries */
        if (offset + 32 < ncs->size) {
            /* Count how many TAG markers appear in next 32 bytes */
            int tag_count = 0;
            for (size_t i = 0; i < 32 && offset + i < ncs->size; i++) {
                if (is_tag_marker(ncs->data[offset + i])) {
                    tag_count++;
                }
            }

            /* If we see multiple TAG markers, we've hit TAG data */
            if (tag_count >= 3) {
                break;
            }
        }

        entry_count++;
        offset += 4;

        /* Safety limit */
        if (entry_count > 500) {
            break;
        }
    }

    return entry_count;
}

/* Parse the lookup table from the binary section */
int ncs_parse_lookup_table(ncs_file_t *ncs) {
    if (!ncs || !ncs->data) {
        return -1;
    }

    /* Initialize lookup table structure */
    ncs->lookup_table.entries = NULL;
    ncs->lookup_table.count = 0;
    ncs->lookup_table.offset = ncs->header.binary_offset;

    /* Detect table size */
    size_t entry_count = detect_lookup_table_size(ncs);

    if (entry_count == 0) {
        /* No lookup table found - this is OK for some file types */
        return 0;
    }

    /* Allocate space for entries */
    ncs->lookup_table.entries = malloc(entry_count * sizeof(uint32_t));
    if (!ncs->lookup_table.entries) {
        fprintf(stderr, "Failed to allocate memory for lookup table\n");
        return -1;
    }

    /* Read all entries */
    size_t offset = ncs->header.binary_offset;
    for (size_t i = 0; i < entry_count; i++) {
        ncs->lookup_table.entries[i] = read_u32_le(ncs->data, offset);
        offset += 4;
    }

    ncs->lookup_table.count = entry_count;

    return 0;
}

/* Search for a field hash in the lookup table
 *
 * Returns:
 *  0 = found, *out_table_index contains the index
 * -1 = not found or error
 */
int ncs_lookup_field_hash(const ncs_file_t *ncs, uint32_t field_hash, size_t *out_table_index) {
    if (!ncs || !out_table_index) {
        return -1;
    }

    if (ncs->lookup_table.count == 0) {
        /* No lookup table available */
        return -1;
    }

    /* Convert field hash to lookup key by shifting right 8 bits
     * Example: 0x69035000 >> 8 = 0x00690350
     */
    uint32_t lookup_key = field_hash >> 8;

    /* Linear search through the table
     * TODO: If table is sorted, use binary search
     */
    for (size_t i = 0; i < ncs->lookup_table.count; i++) {
        if (ncs->lookup_table.entries[i] == lookup_key) {
            *out_table_index = i;
            return 0;  /* Found */
        }
    }

    return -1;  /* Not found */
}
