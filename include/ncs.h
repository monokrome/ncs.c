#ifndef NCS_H
#define NCS_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* NCS file magic number: "NCS\0" in little-endian with type byte in low bits */
#define NCS_MAGIC_MASK 0xFFFFFF00
#define NCS_MAGIC_VALUE 0x53434E00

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

/* Payload header (16 bytes, after file header in decompressed data) */
typedef struct {
    uint32_t entry_count;        /* Number of top-level entries */
    uint32_t flags;              /* Payload flags */
    uint32_t string_bytes;       /* Total bytes in string table */
    uint32_t reserved;           /* Reserved for future use */
} ncs_payload_header_t;

/* NCS file header structure (16 bytes) */
typedef struct {
    /* Raw 16-byte header fields */
    uint32_t magic;              /* 0x53434E00 | type_byte ("NCS\0" + type) */
    uint32_t flags;              /* 0 = uncompressed, non-zero = compressed */
    uint32_t uncompressed_size;  /* Total size after decompression */
    uint32_t body_size;          /* Size of data following header */

    /* Derived/parsed fields */
    uint8_t type_byte;           /* Extracted from magic low byte */
    char *type_name;             /* Type name (e.g., "inv", "itempoollist") */
    size_t type_offset;          /* Offset where type name starts */
    char *format_code;           /* Format code (e.g., "abcefhijl", "abhij") */
    size_t format_offset;        /* Offset where format code starts */
    ncs_format_marker_t marker;  /* Format prefix marker */
    ncs_metadata_t metadata;     /* Metadata section */
    size_t string_table_offset;  /* Where string table begins */
    size_t binary_offset;        /* Where binary section begins */
    size_t payload_offset;       /* Where payload header starts (0 for raw, 16 for container) */
    size_t body_offset;          /* Where body begins (after payload header + header strings) */
    ncs_payload_header_t payload; /* Parsed payload header */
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

/* 2-bit operation codes for entry parsing */
typedef enum {
    NCS_OP_END = 0,          /* Terminate current section */
    NCS_OP_NULL = 1,         /* Entry has null value (None) */
    NCS_OP_NODE = 2,         /* Entry has decoded node value */
    NCS_OP_REF = 3,          /* Entry has reference value */
} ncs_opcode_t;

/* Node kinds (from row_flags & 0x03) - maps to Unreal types */
typedef enum {
    NCS_KIND_NULL = 0,       /* None / uninitialized */
    NCS_KIND_VALUE = 1,      /* Leaf value (FString/FName/FSoftObjectPath/primitive) */
    NCS_KIND_ARRAY = 2,      /* TArray<T> */
    NCS_KIND_STRUCT = 3,     /* UStruct / TMap */
} ncs_kind_t;

/* Value type flags for leaf nodes */
typedef enum {
    NCS_VFLAG_NONE = 0,
    NCS_VFLAG_ASSET = 1 << 0,        /* Asset reference (FSoftObjectPath) */
    NCS_VFLAG_LOCTEXT = 1 << 1,      /* Localization text (32-char hash) */
    NCS_VFLAG_EMPTY = 1 << 2,        /* Empty value */
    NCS_VFLAG_DIALOGUE = 1 << 3,     /* Dialogue event */
    NCS_VFLAG_SKILL = 1 << 4,        /* Skill reference */
} ncs_value_flags_t;

/* Type table entry */
typedef struct {
    uint8_t flags;           /* Bits 0-1: kind, Bit 7: has_self_key */
    uint64_t code_mask;      /* Which type codes this index supports */
} ncs_type_entry_t;

/* Type table */
typedef struct {
    ncs_type_entry_t *entries;
    size_t count;
    size_t code_count;       /* Number of type codes (from format_code length) */
} ncs_type_table_t;

/* Forward declarations for recursive structures */
typedef struct ncs_node ncs_node_t;
typedef struct ncs_entry ncs_entry_t;

/* Asset path (FSoftObjectPath style) */
typedef struct {
    char *type_name;         /* Asset type (e.g., "BlueprintGeneratedClass") */
    char *path;              /* Asset path (e.g., "/Game/Path/Asset.Asset_C") */
} ncs_asset_path_t;

/* Array value */
typedef struct {
    ncs_node_t *elements;
    size_t count;
} ncs_array_t;

/* Struct/object value */
typedef struct {
    ncs_entry_t *entries;
    size_t count;
    char *self_key;          /* Optional self key (when flags & 0x80 or kind == STRUCT) */
} ncs_object_t;

/* Node value union */
typedef union {
    char *string;            /* KIND_VALUE: plain string value */
    ncs_asset_path_t asset;  /* KIND_VALUE with VFLAG_ASSET: asset reference */
    ncs_array_t array;       /* KIND_ARRAY */
    ncs_object_t object;     /* KIND_STRUCT */
} ncs_value_t;

/* Node structure */
struct ncs_node {
    ncs_kind_t kind;
    uint8_t type_index;
    ncs_value_flags_t value_flags;
    ncs_value_t value;
};

/* Entry structure (key-value pair) */
struct ncs_entry {
    char *key;
    ncs_opcode_t opcode;
    ncs_node_t *node;        /* NULL if opcode is NCS_OP_NULL */
    /* Dependency entries (if present) */
    ncs_entry_t *dep_entries;
    size_t dep_count;
};

/* Record structure (top-level entry group) */
typedef struct {
    ncs_entry_t *entries;
    size_t count;
} ncs_record_t;

/* Parsed NCS data (result of full decode) */
typedef struct {
    ncs_record_t *records;
    size_t count;
    ncs_type_table_t types;
    ncs_payload_header_t payload_header;
} ncs_data_t;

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

/* Enhanced bit reader functions */
int ncs_bits_required(size_t count);
uint32_t ncs_bit_reader_read_index(ncs_bit_reader_t *reader, size_t table_size);
int ncs_bit_reader_read_bit(ncs_bit_reader_t *reader);
void ncs_bit_reader_align(ncs_bit_reader_t *reader);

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

/* Audit logging - only available in debug builds or when NCS_ENABLE_AUDIT is defined */
#if defined(NCS_ENABLE_AUDIT) || defined(DEBUG) || !defined(NDEBUG)
#define NCS_AUDIT_AVAILABLE 1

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

#else
#define NCS_AUDIT_AVAILABLE 0

/* No-op stubs when audit is disabled */
#define ncs_audit_enable() ((void)0)
#define ncs_audit_disable() ((void)0)
#define ncs_audit_is_enabled() (0)
#define ncs_audit_record_parse(offset, length, confidence, description) ((void)0)
#define ncs_audit_record_read(offset, length) ((void)0)
#define ncs_audit_report(file_size) ((void)0)
#define ncs_audit_cleanup() ((void)0)

#endif /* NCS_ENABLE_AUDIT */

/* Type table functions */
int ncs_parse_type_table(ncs_bit_reader_t *reader, const char *format_code,
                         ncs_type_table_t *table);
void ncs_free_type_table(ncs_type_table_t *table);
int ncs_type_has_self_key(const ncs_type_table_t *table, uint8_t type_index);

/* Decoder functions */
int ncs_decode_data(ncs_file_t *ncs, ncs_data_t *data);
ncs_node_t *ncs_decode_node(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                            const ncs_type_table_t *types);
int ncs_decode_value(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     ncs_node_t *node);
int ncs_decode_array(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     const ncs_type_table_t *types, ncs_node_t *node);
int ncs_decode_struct(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                      const ncs_type_table_t *types, ncs_node_t *node);
int ncs_parse_entry(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                    const ncs_type_table_t *types, ncs_entry_t *entry);
int ncs_parse_record(ncs_bit_reader_t *reader, const ncs_file_t *ncs,
                     const ncs_type_table_t *types, ncs_record_t *record);

/* Asset path parsing (FSoftObjectPath format: TypeName'value') */
int ncs_parse_asset_path(const char *str, ncs_asset_path_t *path);

/* Memory management */
void ncs_free_node(ncs_node_t *node);
void ncs_free_entries(ncs_entry_t *entries, size_t count);
void ncs_free_entry(ncs_entry_t *entry);
void ncs_free_record(ncs_record_t *record);
void ncs_free_data(ncs_data_t *data);

/* String lookup helper */
const char *ncs_get_string(const ncs_file_t *ncs, uint32_t index);

#endif /* NCS_H */
