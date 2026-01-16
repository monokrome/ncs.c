#ifndef NCS_H
#define NCS_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* Dependencies section (inv format only) */
typedef struct {
    char **deps;             /* Array of dependency strings */
    size_t count;            /* Number of dependencies */
    size_t start_offset;     /* Where dependencies start */
    size_t end_offset;       /* Where dependencies end */
} ncs_dependencies_t;

/* Format prefix marker */
typedef struct {
    uint8_t marker[3];       /* Pre-format marker bytes (e.g., 09 0f 00) */
    size_t offset;           /* Offset of marker */
} ncs_format_marker_t;

/* Metadata section */
typedef struct {
    uint8_t *data;           /* Raw metadata bytes */
    size_t size;             /* Size of metadata section */
    size_t offset;           /* Offset in file */
} ncs_metadata_t;

/* NCS file header structure */
typedef struct {
    uint64_t header1;        /* First 8-byte header value */
    uint64_t header2;        /* Second 8-byte header value */
    char *type_name;         /* Type name (e.g., "inv", "itempoollist") */
    size_t type_offset;      /* Offset where type name starts */
    char *format_code;       /* Format code (e.g., "abcefhijl", "abhij") */
    size_t format_offset;    /* Offset where format code starts */
    ncs_format_marker_t marker;  /* Format prefix marker */
    ncs_metadata_t metadata; /* Metadata section */
    size_t string_table_offset;  /* Where string table begins */
    size_t binary_offset;    /* Where binary section begins */
} ncs_header_t;

/* String table structure */
typedef struct {
    char **strings;          /* Array of string pointers */
    size_t count;            /* Number of strings */
    size_t *offsets;         /* Offset of each string in file */
} ncs_string_table_t;

/* Bit reader for binary sections */
typedef struct {
    const uint8_t *data;     /* Data buffer */
    size_t size;             /* Size of buffer */
    size_t byte_pos;         /* Current byte position */
    int bit_pos;             /* Current bit position (0-7) */
} ncs_bit_reader_t;

/* OBSOLETE: Tag types in binary section
 *
 * WARNING: This interpretation was proven WRONG (2026-01-15)
 * These bytes are NOT type markers - they're parts of bit-packed 12-bit string indices
 * that happen to fall in ASCII range. See docs/BINARY_SECTION_FINDINGS.md
 *
 * Keeping definitions for legacy code only - do not use for new parsing.
 */
typedef enum {
    TAG_A = 0x61,  /* OBSOLETE: Not a tag */
    TAG_B = 0x62,  /* OBSOLETE: Not a tag */
    TAG_C = 0x63,  /* OBSOLETE: Not a tag */
    TAG_E = 0x65,  /* OBSOLETE: Not a tag */
    TAG_F = 0x66,  /* OBSOLETE: Not a tag */
    TAG_H = 0x68,  /* OBSOLETE: Not a tag */
    TAG_I = 0x69,  /* OBSOLETE: Not a tag */
    TAG_J = 0x6A,  /* OBSOLETE: Not a tag */
    TAG_L = 0x6C,  /* OBSOLETE: Not a tag */
    TAG_X = 0x78,  /* OBSOLETE: Not a tag */
} ncs_tag_type_t;

/* TAG_X data types */
typedef enum {
    TAG_X_EMPTY,          /* No data */
    TAG_X_STRING,         /* ASCII string (enum value, identifier) */
    TAG_X_NUMERIC_PARAMS, /* Null-separated numeric parameters */
    TAG_X_BINARY,         /* Binary data */
} ncs_tag_x_type_t;

/* TAG_X structure */
typedef struct {
    size_t offset;        /* Offset in file */
    size_t size;          /* Data size (excluding TAG_X marker) */
    ncs_tag_x_type_t type; /* Data type */
    uint8_t *data;        /* Raw data (malloc'd, size bytes) */
} ncs_tag_x_t;

/* Binary section tag */
typedef struct {
    ncs_tag_type_t type;     /* Tag type */
    size_t offset;           /* Offset in file */
    size_t data_offset;      /* Offset of data after tag */
    uint32_t value;          /* Parsed value (if applicable) */
} ncs_tag_t;

/* Binary section structure */
typedef struct {
    ncs_tag_t *tags;         /* Array of parsed tags */
    size_t tag_count;        /* Number of tags */
    size_t offset;           /* Start of binary section */
    size_t size;             /* Size of binary section */
} ncs_binary_t;

/* Field hash lookup table structure */
typedef struct {
    uint32_t *entries;       /* Array of lookup table entries */
    size_t count;            /* Number of entries */
    size_t offset;           /* Offset in file where table starts */
} ncs_lookup_table_t;

/* NCS file structure */
typedef struct {
    uint8_t *data;           /* Raw file data */
    size_t size;             /* File size in bytes */
    ncs_header_t header;     /* Parsed header */
    ncs_dependencies_t deps; /* Dependencies (inv only) */
    ncs_string_table_t strings;  /* Parsed string table */
    ncs_lookup_table_t lookup_table;  /* Field hash lookup table */
    ncs_binary_t binary;     /* Parsed binary section */
} ncs_file_t;

/* Function declarations */
ncs_file_t *ncs_load(const char *filename);
void ncs_free(ncs_file_t *ncs);

/* Parsing functions */
int ncs_parse_header(ncs_file_t *ncs);
int ncs_parse_dependencies(ncs_file_t *ncs);
int ncs_parse_format_marker(ncs_file_t *ncs);
int ncs_parse_metadata(ncs_file_t *ncs);
int ncs_parse_strings(ncs_file_t *ncs, size_t max_strings);
int ncs_parse_binary(ncs_file_t *ncs);

/* Bit reader functions */
void ncs_bit_reader_init(ncs_bit_reader_t *reader, const uint8_t *data, size_t size);
uint32_t ncs_bit_reader_read(ncs_bit_reader_t *reader, int n);
int ncs_bit_reader_has_bits(ncs_bit_reader_t *reader, int n);
size_t ncs_bit_reader_tell(ncs_bit_reader_t *reader);

/* Analysis functions */
void ncs_analyze_complete(const ncs_file_t *ncs);
void ncs_print_section_map(const ncs_file_t *ncs);
void ncs_print_dependencies(const ncs_file_t *ncs);
void ncs_print_format_marker(const ncs_file_t *ncs);
void ncs_print_metadata(const ncs_file_t *ncs);
void ncs_print_header(const ncs_file_t *ncs);
void ncs_print_strings(const ncs_file_t *ncs, int show_all);
void ncs_print_binary_tags(const ncs_file_t *ncs, int limit);
void ncs_print_hex(const uint8_t *data, size_t offset, size_t length);

/* Utility functions */
const char *ncs_tag_name(ncs_tag_type_t tag);
int ncs_is_valid_tag(uint8_t byte, const char *format_code);

/* Part analysis functions */
void ncs_analyze_parts(const ncs_file_t *ncs);
void ncs_count_parts_by_manufacturer(const ncs_file_t *ncs);

/* Binary data parsing functions */
void ncs_extract_serial_indices(const ncs_file_t *ncs);
void ncs_decode_tag_values(const ncs_file_t *ncs, int limit);
void ncs_analyze_tag_structures(const ncs_file_t *ncs);
void ncs_deep_parse(const ncs_file_t *ncs);
void ncs_build_object_tree(const ncs_file_t *ncs);
void ncs_correlate_patterns(const ncs_file_t *ncs);
void ncs_analyze_containers(const ncs_file_t *ncs);
void ncs_decode_objects(const ncs_file_t *ncs);
void ncs_analyze_tag_sizes(const ncs_file_t *ncs);
void ncs_output_final(const ncs_file_t *ncs);
void ncs_cross_file_analysis(const char *dir_path);
void ncs_decode_field_hashes(const ncs_file_t *ncs);
void ncs_output_game_objects(const ncs_file_t *ncs, int object_limit);
void ncs_output_summary(const ncs_file_t *ncs);

/* TAG_X parsing functions */
#include <stdbool.h>
#include <stdio.h>

size_t ncs_parse_tag_x(const ncs_file_t *ncs, size_t pos, ncs_tag_x_t *tag);
void ncs_decode_tag_x_string(const ncs_tag_x_t *tag, char *output, size_t output_size);
size_t ncs_decode_tag_x_numeric_params(const ncs_tag_x_t *tag, double *values, size_t max_values);
void ncs_print_tag_x(const ncs_tag_x_t *tag, FILE *out);
void ncs_free_tag_x(ncs_tag_x_t *tag);

/* TSV output functions */
void ncs_output_tsv(const ncs_file_t *ncs, const char *output_path);
void ncs_output_tsv_strings(const ncs_file_t *ncs, const char *output_path);

/* Field hash mapping */
const char* ncs_get_field_name(const ncs_file_t *ncs, uint32_t hash);

/* Lookup table functions */
int ncs_parse_lookup_table(ncs_file_t *ncs);
int ncs_lookup_field_hash(const ncs_file_t *ncs, uint32_t hash, size_t *out_table_index);

/* Audit logging types */
typedef enum {
    NCS_CONFIDENCE_NONE = 0,
    NCS_CONFIDENCE_VERY_LOW = 1,
    NCS_CONFIDENCE_LOW = 2,
    NCS_CONFIDENCE_MEDIUM = 3,
    NCS_CONFIDENCE_HIGH = 4,
} ncs_confidence_t;

/* Audit logging functions */
void ncs_audit_enable(void);
void ncs_audit_disable(void);
int ncs_audit_is_enabled(void);
void ncs_audit_record_parse(size_t offset, size_t length,
                           ncs_confidence_t confidence, const char *description);
void ncs_audit_record_read(size_t offset, size_t length); /* Legacy - use record_parse */
void ncs_audit_report(size_t file_size);
void ncs_audit_cleanup(void);

#endif /* NCS_H */
