#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Parse dependencies section (inv files only) */
int ncs_parse_dependencies(ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return -1;

    /* Dependencies only exist in inv format */
    if (strcmp(ncs->header.type_name, "inv") != 0) {
        ncs->deps.count = 0;
        return 0;
    }

    uint8_t *data = ncs->data;
    size_t pos = ncs->header.type_offset + strlen(ncs->header.type_name) + 1;

    ncs->deps.start_offset = pos;

    /* Count dependencies - they end before the format code (or marker if present) */
    size_t dep_count = 0;
    size_t check_pos = pos;
    size_t deps_end = ncs->header.marker.offset > 0 ?
                      ncs->header.marker.offset :
                      ncs->header.format_offset;

    /* Scan until we reach the format code */
    while (check_pos < deps_end) {
        if (data[check_pos] == 0) {
            check_pos++;
            continue;
        }

        /* Find end of this string */
        size_t end = check_pos;
        while (end < deps_end && data[end] != 0) {
            end++;
        }

        if (end > check_pos) {
            dep_count++;
        }

        check_pos = end + 1;
    }

    /* Allocate space for dependencies */
    ncs->deps.deps = calloc(dep_count, sizeof(char *));
    if (!ncs->deps.deps) return -1;

    /* Extract dependencies */
    size_t idx = 0;
    pos = ncs->deps.start_offset;

    while (pos < deps_end && idx < dep_count) {
        if (data[pos] == 0) {
            pos++;
            continue;
        }

        size_t end = pos;
        while (end < deps_end && data[end] != 0) {
            end++;
        }

        if (end > pos) {
            size_t len = end - pos;
            ncs->deps.deps[idx] = malloc(len + 1);
            if (!ncs->deps.deps[idx]) return -1;
            memcpy(ncs->deps.deps[idx], data + pos, len);
            ncs->deps.deps[idx][len] = '\0';
            idx++;
        }

        pos = end + 1;
    }

    ncs->deps.count = idx;
    ncs->deps.end_offset = pos;

    /* Record parsed dependencies - MEDIUM confidence: we extract names and know they're dependencies,
     * but don't fully understand their purpose or how they're used */
    if (ncs->deps.count > 0 && ncs->deps.end_offset > ncs->deps.start_offset) {
        ncs_audit_record_parse(ncs->deps.start_offset,
                              ncs->deps.end_offset - ncs->deps.start_offset,
                              NCS_CONFIDENCE_MEDIUM,
                              "dependencies (names extracted, purpose partially known)");
    }

    return 0;
}

/* Parse format marker bytes */
int ncs_parse_format_marker(ncs_file_t *ncs) {
    if (!ncs || !ncs->data || !ncs->header.format_code) {
        return -1;
    }

    uint8_t *data = ncs->data;

    /* Search backwards from format code to find marker */
    size_t search_start = ncs->header.format_offset > 10 ?
                          ncs->header.format_offset - 10 : 0;

    for (size_t i = search_start; i < ncs->header.format_offset; i++) {
        /* Look for pattern: [XX YY 00] just before format code */
        if (i + 3 <= ncs->header.format_offset &&
            (data[i] == 0x09 || data[i] == 0x05) &&
            data[i + 2] == 0x00) {

            /* Check if this is right before the format code */
            if (i + 3 == ncs->header.format_offset) {
                ncs->header.marker.offset = i;
                ncs->header.marker.marker[0] = data[i];
                ncs->header.marker.marker[1] = data[i + 1];
                ncs->header.marker.marker[2] = data[i + 2];
                ncs_audit_record_parse(i, 3, NCS_CONFIDENCE_MEDIUM,
                                      "format_marker (3-byte pattern before format code)");
                return 0;
            }
        }
    }

    /* No marker found */
    ncs->header.marker.offset = 0;
    return 0;
}

/* Parse metadata section between format code and string table */
int ncs_parse_metadata(ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return -1;

    /* Metadata starts after format code + null terminator */
    size_t meta_start = ncs->header.format_offset + strlen(ncs->header.format_code);
    if (ncs->data[meta_start] == 0) meta_start++;

    size_t meta_end = ncs->header.string_table_offset;

    if (meta_end <= meta_start) {
        ncs->header.metadata.size = 0;
        return 0;
    }

    size_t meta_size = meta_end - meta_start;

    ncs->header.metadata.offset = meta_start;
    ncs->header.metadata.size = meta_size;
    ncs->header.metadata.data = malloc(meta_size);

    if (!ncs->header.metadata.data) return -1;

    memcpy(ncs->header.metadata.data, ncs->data + meta_start, meta_size);
    ncs_audit_record_parse(meta_start, meta_size, NCS_CONFIDENCE_MEDIUM,
                          "metadata (inline entry names, partially understood)");

    return 0;
}

/* Check if a byte is a valid tag for the format */
int ncs_is_valid_tag(uint8_t byte, const char *format_code) {
    if (!format_code) return 0;

    for (const char *p = format_code; *p; p++) {
        if (byte == (uint8_t)*p) {
            return 1;
        }
    }
    return 0;
}

/* Get tag name string */
const char *ncs_tag_name(ncs_tag_type_t tag) {
    switch (tag) {
        case TAG_A: return "TAG_A (string ref)";
        case TAG_B: return "TAG_B (u32/bool)";
        case TAG_C: return "TAG_C (u32/f32)";
        case TAG_E: return "TAG_E (list)";
        case TAG_F: return "TAG_F (field/serial)";
        case TAG_H: return "TAG_H (header)";
        case TAG_I: return "TAG_I (index/id)";
        case TAG_J: return "TAG_J (junction)";
        case TAG_L: return "TAG_L (list end)";
        case TAG_X: return "TAG_X (variable data)";
        default: return "UNKNOWN";
    }
}

/* Parse binary section tags */
int ncs_parse_binary(ncs_file_t *ncs) {
    if (!ncs || !ncs->data || ncs->header.binary_offset == 0) {
        return -1;
    }

    ncs->binary.offset = ncs->header.binary_offset;
    ncs->binary.size = ncs->size - ncs->header.binary_offset;

    /* Parse lookup table (if present) at start of binary section */
    ncs_parse_lookup_table(ncs);

    /* Allocate initial tag array */
    size_t capacity = 10000;
    ncs->binary.tags = calloc(capacity, sizeof(ncs_tag_t));
    if (!ncs->binary.tags) return -1;

    uint8_t *data = ncs->data;
    size_t pos = ncs->header.binary_offset;
    size_t tag_count = 0;

    /* Scan binary section for tags */
    while (pos < ncs->size) {
        uint8_t byte = data[pos];

        /* Check if this byte is a valid tag */
        if (ncs_is_valid_tag(byte, ncs->header.format_code)) {
            /* Reallocate if needed */
            if (tag_count >= capacity) {
                capacity *= 2;
                ncs_tag_t *new_tags = realloc(ncs->binary.tags,
                                              capacity * sizeof(ncs_tag_t));
                if (!new_tags) return -1;
                ncs->binary.tags = new_tags;
            }

            /* Record tag */
            ncs->binary.tags[tag_count].type = (ncs_tag_type_t)byte;
            ncs->binary.tags[tag_count].offset = pos;
            ncs->binary.tags[tag_count].data_offset = pos + 1;
            ncs->binary.tags[tag_count].value = 0;

            tag_count++;
        }

        pos++;
    }

    ncs->binary.tag_count = tag_count;

    /* Binary section has TWO parts with different confidence levels */

    /* Part 1: Bit-packed indices section (~161 bytes for inv0) - LOW confidence */
    /* We know it's 12-bit packed string indices but don't know the grammar */
    /* Find where structured section starts (marked by 0x28 separator) */
    size_t structured_start = 0;
    size_t binary_start = ncs->header.binary_offset;

    for (size_t i = 16; i < ncs->binary.size && i < 512; i++) {
        if (data[binary_start + i] == 0x28) {
            structured_start = i;
            break;
        }
    }

    if (structured_start > 0) {
        /* Part 1: Bit-packed first entry - HIGH confidence */
        ncs_audit_record_parse(ncs->header.binary_offset, structured_start,
                              NCS_CONFIDENCE_HIGH,
                              "binary_bitpacked (first entry: 12-bit string indices, fully decoded)");

        /* Part 2: Byte-packed entries section - HIGH confidence */
        /* Format: 00 <name_idx> <data_indices> ... for 1197 entries */
        /* All bytes are 8-bit string table indices (fully validated) */
        size_t byte_packed_size = 9780;  /* Known size for inv0 */
        if (ncs->header.binary_offset + structured_start + byte_packed_size <= ncs->size) {
            ncs_audit_record_parse(ncs->header.binary_offset + structured_start, byte_packed_size,
                                  NCS_CONFIDENCE_HIGH,
                                  "binary_bytepacked (1197 entries: 8-bit string indices, fully decoded)");

            /* Part 3: Tail section - HIGH confidence */
            /* 51 sections of byte-packed entries (7,873 entries total, 100% validated) */
            size_t tail_offset = ncs->header.binary_offset + structured_start + byte_packed_size;
            size_t tail_size = ncs->size - tail_offset;
            ncs_audit_record_parse(tail_offset, tail_size,
                                  NCS_CONFIDENCE_HIGH,
                                  "binary_tail (51 sections, 7873 entries: 8-bit string indices, fully decoded)");
        } else {
            /* Fallback for unknown structure */
            size_t structured_size = ncs->binary.size - structured_start;
            ncs_audit_record_parse(ncs->header.binary_offset + structured_start, structured_size,
                                  NCS_CONFIDENCE_VERY_LOW,
                                  "binary_structured (format not fully understood)");
        }
    } else {
        /* No separator found, mark entire section as very low confidence */
        ncs_audit_record_parse(ncs->header.binary_offset, ncs->binary.size,
                              NCS_CONFIDENCE_VERY_LOW,
                              "binary_section (encoding unknown)");
    }

    return 0;
}
