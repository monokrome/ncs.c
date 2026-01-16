# NCS Library API Documentation

## Overview

`libncs` is a C library for parsing Borderlands 4 NCS (Nexus Config Store) binary files. It provides low-level access to:

- String table extraction
- Binary section decoding (12-bit and 8-bit packed indices)
- Format detection and validation
- Audit and confidence reporting

## Installation

See [BUILD.md](BUILD.md) for build instructions.

Link against the library:

```bash
gcc myapp.c -lncs -o myapp
```

Or with CMake:

```cmake
target_link_libraries(myapp ncs)
```

## Quick Start

```c
#include <ncs.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin>\n", argv[0]);
        return 1;
    }

    // Load NCS file
    ncs_file_t *ncs = ncs_load_file(argv[1]);
    if (!ncs) {
        fprintf(stderr, "Failed to load file\n");
        return 1;
    }

    // Access parsed data
    printf("Type: %s\n", ncs->header.type_name);
    printf("Format: %s\n", ncs->header.format_code);
    printf("Strings: %zu\n", ncs->string_table.count);

    // Cleanup
    ncs_free(ncs);
    return 0;
}
```

## Core API

### File Loading

#### `ncs_file_t* ncs_load_file(const char *path)`

Load and parse an NCS file.

**Parameters:**
- `path` - Path to the NCS binary file

**Returns:**
- Pointer to `ncs_file_t` structure on success
- `NULL` on error

**Example:**
```c
ncs_file_t *ncs = ncs_load_file("Nexus-Data-inv0.bin");
if (!ncs) {
    perror("Failed to load file");
    return 1;
}
```

#### `void ncs_free(ncs_file_t *ncs)`

Free all memory associated with an NCS file.

**Parameters:**
- `ncs` - Pointer to NCS file structure

**Example:**
```c
ncs_free(ncs);
```

### Header Access

```c
typedef struct {
    char *type_name;          // "inv", "itempoollist", etc.
    char *format_code;        // "abcehijl", "abhij", etc.
    size_t type_offset;
    size_t format_offset;
    size_t string_table_offset;
    size_t binary_offset;
    // ...
} ncs_header_t;
```

**Example:**
```c
printf("File type: %s\n", ncs->header.type_name);
printf("Format code: %s\n", ncs->header.format_code);
```

### String Table Access

```c
typedef struct {
    char **strings;           // Array of null-terminated strings
    size_t count;            // Number of strings
    size_t offset;           // File offset
    size_t size;             // Total size in bytes
} ncs_string_table_t;
```

**Example:**
```c
// Iterate over all strings
for (size_t i = 0; i < ncs->string_table.count; i++) {
    printf("[%zu] %s\n", i, ncs->string_table.strings[i]);
}

// Access specific string
if (idx < ncs->string_table.count) {
    const char *str = ncs->string_table.strings[idx];
    printf("String at index %zu: %s\n", idx, str);
}
```

### Dependencies

```c
typedef struct {
    char **deps;             // Array of dependency names
    size_t count;           // Number of dependencies
} ncs_dependencies_t;
```

**Example:**
```c
// Print all dependencies (inv files only)
for (size_t i = 0; i < ncs->deps.count; i++) {
    printf("Dependency: %s\n", ncs->deps.deps[i]);
}
```

## Bit Reader API

For custom parsing of bit-packed sections:

### `void ncs_bit_reader_init(ncs_bit_reader_t *reader, const uint8_t *data, size_t size)`

Initialize a bit reader.

**Parameters:**
- `reader` - Pointer to bit reader structure
- `data` - Pointer to binary data
- `size` - Size of data in bytes

### `uint32_t ncs_bit_reader_read(ncs_bit_reader_t *reader, int n_bits)`

Read n bits (LSB-first) from the stream.

**Parameters:**
- `reader` - Pointer to bit reader
- `n_bits` - Number of bits to read (1-32)

**Returns:**
- The read value

**Example:**
```c
ncs_bit_reader_t reader;
ncs_bit_reader_init(&reader, ncs->data + ncs->header.binary_offset, 161);

// Read 12-bit indices
while (ncs_bit_reader_has_bits(&reader, 12)) {
    uint32_t index = ncs_bit_reader_read(&reader, 12);
    if (index < ncs->string_table.count) {
        printf("String: %s\n", ncs->string_table.strings[index]);
    }
}
```

### `int ncs_bit_reader_has_bits(ncs_bit_reader_t *reader, int n_bits)`

Check if n bits are available.

**Returns:**
- Non-zero if n bits are available
- 0 otherwise

### `size_t ncs_bit_reader_tell(ncs_bit_reader_t *reader)`

Get current byte position.

**Returns:**
- Current byte offset in the stream

## Audit API

Track parsing coverage and confidence:

### `void ncs_audit_record_parse(size_t offset, size_t size, ncs_confidence_t confidence, const char *label)`

Record a parsed region.

**Parameters:**
- `offset` - Start offset in file
- `size` - Number of bytes
- `confidence` - Confidence level (HIGH, MEDIUM, LOW, VERY_LOW)
- `label` - Description of what was parsed

**Example:**
```c
ncs_audit_record_parse(
    0x12b2b,
    161,
    NCS_CONFIDENCE_HIGH,
    "bit-packed section"
);
```

### `void ncs_audit_print_report(const char *filename, size_t file_size)`

Print coverage audit report.

**Parameters:**
- `filename` - Optional filename for report header
- `file_size` - Total file size

**Example:**
```c
ncs_audit_print_report("inv0.bin", ncs->size);
```

## Data Structures

### `ncs_file_t`

Complete NCS file structure:

```c
typedef struct {
    uint8_t *data;                    // Raw file data
    size_t size;                      // File size
    ncs_header_t header;              // Header information
    ncs_dependencies_t deps;          // Dependencies
    ncs_string_table_t string_table;  // String table
    ncs_binary_section_t binary;      // Binary section
} ncs_file_t;
```

### Confidence Levels

```c
typedef enum {
    NCS_CONFIDENCE_NONE = 0,
    NCS_CONFIDENCE_VERY_LOW = 1,
    NCS_CONFIDENCE_LOW = 2,
    NCS_CONFIDENCE_MEDIUM = 3,
    NCS_CONFIDENCE_HIGH = 4
} ncs_confidence_t;
```

## Error Handling

Most functions return `NULL` or `-1` on error. Always check return values:

```c
ncs_file_t *ncs = ncs_load_file(path);
if (!ncs) {
    fprintf(stderr, "Error: Could not load %s\n", path);
    return 1;
}

if (ncs_parse_dependencies(ncs) != 0) {
    fprintf(stderr, "Error: Failed to parse dependencies\n");
    ncs_free(ncs);
    return 1;
}
```

## Complete Example

```c
#include <ncs.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin>\n", argv[0]);
        return 1;
    }

    // Load file
    ncs_file_t *ncs = ncs_load_file(argv[1]);
    if (!ncs) {
        perror("Failed to load file");
        return 1;
    }

    // Print header info
    printf("=== NCS File Info ===\n");
    printf("Type: %s\n", ncs->header.type_name);
    printf("Format: %s\n", ncs->header.format_code);
    printf("Strings: %zu\n", ncs->string_table.count);
    printf("Dependencies: %zu\n", ncs->deps.count);

    // Print first 10 strings
    printf("\n=== First 10 Strings ===\n");
    size_t limit = ncs->string_table.count < 10 ? ncs->string_table.count : 10;
    for (size_t i = 0; i < limit; i++) {
        printf("[%zu] %s\n", i, ncs->string_table.strings[i]);
    }

    // Print dependencies
    if (ncs->deps.count > 0) {
        printf("\n=== Dependencies ===\n");
        for (size_t i = 0; i < ncs->deps.count; i++) {
            printf("  - %s\n", ncs->deps.deps[i]);
        }
    }

    // Print audit report
    printf("\n=== Parse Coverage ===\n");
    ncs_audit_print_report(argv[1], ncs->size);

    // Cleanup
    ncs_free(ncs);
    return 0;
}
```

Compile and run:

```bash
gcc -o ncs_info ncs_info.c -lncs
./ncs_info Nexus-Data-inv0.bin
```

## Thread Safety

The library is **not thread-safe** by default. Do not share `ncs_file_t` pointers between threads without external synchronization.

Safe usage:
- One `ncs_file_t` per thread
- External mutex if sharing required

## Memory Management

- All returned strings are owned by the `ncs_file_t` structure
- Do not `free()` individual strings
- Call `ncs_free()` exactly once per loaded file
- Do not use any pointers after calling `ncs_free()`

## Limitations

- Maximum file size: System memory dependent
- String table: Up to `SIZE_MAX` strings
- Bit reader: Up to 32 bits per read
- No streaming support (entire file loaded into memory)

## Further Reading

- [BUILD.md](BUILD.md) - Build instructions
- [BINARY_SECTION_FINDINGS.md](BINARY_SECTION_FINDINGS.md) - Format details
- [CONTRIBUTING.md](../CONTRIBUTING.md) - Development guidelines
