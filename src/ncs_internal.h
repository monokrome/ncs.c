#ifndef NCS_INTERNAL_H
#define NCS_INTERNAL_H

#include "ncs.h"
#include "ncs_stream.h"

/* Little-endian readers shared across parser and stream modules */
static inline uint16_t ncs_read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t ncs_read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint64_t ncs_read_u64_le(const uint8_t *p) {
    return (uint64_t)ncs_read_u32_le(p) | ((uint64_t)ncs_read_u32_le(p + 4) << 32);
}

/*
 * Internal decode functions using abstract bit reader.
 * These are shared implementations used by both the public slice-based
 * API and the streaming API.
 */
ncs_node_t *ncs_decode_node_impl(ncs_bit_read_if_t *rif,
                                  const ncs_string_table_t *strings,
                                  const ncs_type_table_t *types);

int ncs_decode_value_impl(ncs_bit_read_if_t *rif,
                           const ncs_string_table_t *strings,
                           ncs_node_t *node);

int ncs_decode_array_impl(ncs_bit_read_if_t *rif,
                           const ncs_string_table_t *strings,
                           const ncs_type_table_t *types,
                           ncs_node_t *node);

int ncs_decode_struct_impl(ncs_bit_read_if_t *rif,
                            const ncs_string_table_t *strings,
                            const ncs_type_table_t *types,
                            ncs_node_t *node);

int ncs_parse_entry_impl(ncs_bit_read_if_t *rif,
                          const ncs_string_table_t *strings,
                          const ncs_type_table_t *types,
                          ncs_entry_t *entry);

int ncs_parse_record_impl(ncs_bit_read_if_t *rif,
                           const ncs_string_table_t *strings,
                           const ncs_type_table_t *types,
                           ncs_record_t *record);

int ncs_parse_type_table_impl(ncs_bit_read_if_t *rif,
                               const char *format_code,
                               ncs_type_table_t *table);

#endif /* NCS_INTERNAL_H */
