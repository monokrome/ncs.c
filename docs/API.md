# NCS Library API Documentation

## Overview

`libncs` is a C library for parsing Borderlands 4 NCS (Nexus Config Store) binary files. It provides:

- File loading and header/string parsing
- Full binary section decoding (type tables, records, structs, arrays, values)
- Streaming reader interface for processing data without full memory loading
- Oodle decompression (native library or external command)
- Audit and confidence reporting

## Quick Start

```c
#include <ncs.h>
#include <ncs_compress.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) return 1;

    ncs_compress_init();

    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) return 1;

    ncs_parse_header(ncs);
    ncs_parse_strings(ncs, 0);

    printf("Type: %s\n", ncs->header.type_name);
    printf("Format: %s\n", ncs->header.format_code);
    printf("Strings: %zu\n", ncs->strings.count);

    ncs_free(ncs);
    ncs_compress_cleanup();
    return 0;
}
```

## Core API

### File Loading

#### `ncs_file_t* ncs_load(const char *path)`

Load an NCS file into memory.

- **Returns:** Pointer to `ncs_file_t` on success, `NULL` on error

#### `void ncs_free(ncs_file_t *ncs)`

Free all memory associated with an NCS file.

### Parsing

#### `int ncs_parse_header(ncs_file_t *ncs)`

Parse file header, payload header, type name, and format code.

#### `int ncs_parse_strings(ncs_file_t *ncs, size_t max_strings)`

Parse string table blocks. Pass `0` for `max_strings` to parse all.

#### `int ncs_decode_data(ncs_file_t *ncs, ncs_data_t *data)`

Decode the binary section into typed records. Call after `ncs_parse_header` and `ncs_parse_strings`.

```c
ncs_data_t data;
if (ncs_decode_data(ncs, &data) == 0) {
    printf("Types: %zu, Records: %zu\n", data.types.count, data.count);

    for (size_t r = 0; r < data.count; r++) {
        ncs_record_t *rec = &data.records[r];
        for (size_t e = 0; e < rec->count; e++) {
            printf("  key: %s\n", rec->entries[e].key);
        }
    }

    ncs_free_data(&data);
}
```

### String Lookup

#### `const char* ncs_get_string(const ncs_file_t *ncs, uint32_t index)`

Look up a string by index. Returns `NULL` if index is out of range.

## Streaming API

Defined in `<ncs_stream.h>`. Allows parsing NCS data through an abstract byte reader without loading the entire file.

### Byte Reader

```c
typedef struct {
    void *ctx;
    int (*read)(void *ctx, uint8_t *buf, size_t len);
} ncs_reader_t;
```

The `read` callback should return bytes read (>0), 0 on EOF, or -1 on error.

#### Memory Reader

```c
ncs_mem_reader_t mr;
ncs_mem_reader_init(&mr, data, size);
ncs_reader_t reader = ncs_reader_from_mem(&mr);
```

#### Decompression Reader

Block-at-a-time Oodle decompression:

```c
ncs_decompress_reader_t dr;
ncs_decompress_reader_init(&dr, body, body_len, expected_size);
ncs_reader_t reader = ncs_reader_from_decompress(&dr);
// ... use reader ...
ncs_decompress_reader_free(&dr);
```

### Streaming Parse

#### `int ncs_stream_parse(ncs_reader_t *reader, ncs_stream_result_t *result)`

Parse a complete decompressed NCS payload through a reader. The reader should be positioned at the start of the payload header.

```c
ncs_stream_result_t result;
if (ncs_stream_parse(&reader, &result) == 0) {
    printf("Type: %s\n", result.type_name);
    printf("Format: %s\n", result.format_code);
    printf("Strings: %zu\n", result.strings.count);
    printf("Records: %zu\n", result.data.count);
    ncs_stream_result_free(&result);
}
```

### Streaming Bit Reader

For custom streaming bit-level access:

```c
ncs_stream_bit_reader_t sbr;
ncs_stream_bit_reader_init(&sbr, reader);

uint32_t val = ncs_stream_bit_reader_read(&sbr, 12);
int has = ncs_stream_bit_reader_has_bits(&sbr, 8);
ncs_stream_bit_reader_align(&sbr);
```

### Bit Reader Interface (vtable)

Both slice and stream bit readers can be used through a common interface:

```c
ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(&slice_reader);
// or
ncs_bit_read_if_t rif = ncs_bit_read_if_from_stream(&stream_reader);

uint32_t val = rif.read_bits(rif.ctx, 12);
int has = rif.has_bits(rif.ctx, 8);
```

## Compression API

Defined in `<ncs_compress.h>`.

```c
ncs_compress_init();

// Configure Oodle provider (one of):
ncs_compress_set_oodle_library("oo2core_9_win64.dll");
ncs_compress_set_oodle_exec("wine /path/to/ooz.exe -d");

// Check availability
if (ncs_compress_available()) {
    size_t out_size;
    ncs_compress_error_t err = ncs_decompress(src, src_len, dst, dst_len, &out_size);
}

ncs_compress_cleanup();
```

## Bit Reader API

For direct bit-level access to binary sections:

```c
ncs_bit_reader_t reader;
ncs_bit_reader_init(&reader, data, size);

uint32_t val = ncs_bit_reader_read(&reader, 12);  // Read 12 bits LSB-first
int bit = ncs_bit_reader_read_bit(&reader);        // Read single bit
int has = ncs_bit_reader_has_bits(&reader, n);      // Check availability
size_t pos = ncs_bit_reader_tell(&reader);          // Current byte position
ncs_bit_reader_align(&reader);                      // Align to next byte
uint32_t idx = ncs_bit_reader_read_index(&reader, table_size); // Read index sized for table
```

## Data Structures

### `ncs_file_t`

```c
typedef struct {
    uint8_t *data;               // Raw file data
    size_t size;                 // File size
    ncs_header_t header;         // Parsed header
    ncs_dependencies_t deps;     // Dependencies (inv only)
    ncs_string_table_t strings;  // String table
    ncs_binary_t binary;         // Binary section info
} ncs_file_t;
```

### `ncs_data_t`

```c
typedef struct {
    ncs_record_t *records;       // Decoded records
    size_t count;                // Number of records
    ncs_type_table_t types;      // Type table
} ncs_data_t;
```

### `ncs_record_t` / `ncs_entry_t` / `ncs_node_t`

```c
// Record: group of key-value entries
typedef struct {
    ncs_entry_t *entries;
    size_t count;
} ncs_record_t;

// Entry: key + opcode + node
struct ncs_entry {
    char *key;
    ncs_opcode_t opcode;     // NCS_OP_END, NCS_OP_NULL, NCS_OP_NODE, NCS_OP_REF
    ncs_node_t *node;
};

// Node: typed value (recursive)
struct ncs_node {
    ncs_kind_t kind;             // NCS_KIND_NULL, VALUE, ARRAY, STRUCT
    uint8_t type_index;
    ncs_value_flags_t value_flags;
    ncs_value_t value;           // Union: string, asset, array, object
};
```

## Memory Management

- `ncs_free(ncs)` — free a loaded file
- `ncs_free_data(data)` — free decoded data
- `ncs_free_node(node)` — free a single node
- `ncs_free_record(record)` — free a record's entries
- `ncs_stream_result_free(result)` — free streaming parse result
- `ncs_decompress_reader_free(dr)` — free decompression reader

All returned strings are owned by their parent structure. Do not free them individually.

## Error Handling

Most functions return `0` on success, `-1` on error. Pointer-returning functions return `NULL` on error.

## Thread Safety

The library is not thread-safe. Use one `ncs_file_t` per thread, or synchronize externally.

## Further Reading

- [BUILD.md](BUILD.md) - Build instructions
- [EXAMPLES.md](EXAMPLES.md) - Code examples
- [BINARY_SECTION_FINDINGS.md](BINARY_SECTION_FINDINGS.md) - Format research notes
