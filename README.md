# ncs.c - NCS File Parser

[![Build](https://github.com/monokrome/ncs.c/actions/workflows/build.yml/badge.svg)](https://github.com/monokrome/ncs.c/actions/workflows/build.yml)
[![License](https://img.shields.io/badge/license-BSD--2--Clause-blue.svg)](LICENSE)

C library and CLI for parsing Borderlands 4 NCS (Nexus Config Store) files. Handles both compressed (Oodle) and decompressed payloads, with full support for the bit-packed binary format including type tables, records, structs, arrays, and values.

## Features

- **Full binary decode** - Type tables, records, nodes (structs, arrays, values, asset paths)
- **Streaming reader** - Abstract `ncs_reader_t` interface with buffered bit reader for processing data without loading entire files into memory
- **Oodle decompression** - Native library or external command support, with streaming block-at-a-time decompression
- **Library + CLI** - Use as a C library (`libncs.a`) or standalone tool
- **Cross-platform** - Linux (x64/arm64), macOS (x64/arm64), Windows (x64)

## Quick Start

### Pre-built Binaries

Download from [Releases](https://github.com/monokrome/ncs.c/releases):

- `ncs-linux-x64.tar.gz` / `ncs-linux-arm64.tar.gz`
- `ncs-macos-x64.tar.gz` / `ncs-macos-arm64.tar.gz`
- `ncs-windows-x64.tar.gz`

### Build from Source

```bash
make
```

For Oodle compression support, use CMake:

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

See [docs/BUILD.md](docs/BUILD.md) for detailed instructions.

## Usage

### CLI

```bash
./ncs file.bin                        # Parse and show header + strings
./ncs -d file.bin                     # Decode binary section
./ncs -a file.bin                     # Show all strings
./ncs --audit report.log file.bin     # Generate parse coverage report

# Compressed files (requires Oodle):
./ncs --oodle-dll oo2core_9_win64.dll file.ncs
./ncs --oodle-exec "wine /path/to/ooz.exe -d" file.ncs
```

### Library

```c
#include <ncs.h>
#include <ncs_compress.h>

ncs_compress_init();

ncs_file_t *ncs = ncs_load("file.bin");
ncs_parse_header(ncs);
ncs_parse_strings(ncs, 0);

printf("Type: %s\n", ncs->header.type_name);
printf("Format: %s\n", ncs->header.format_code);
printf("Strings: %zu\n", ncs->strings.count);

ncs_data_t data;
if (ncs_decode_data(ncs, &data) == 0) {
    printf("Records: %zu, Types: %zu\n", data.count, data.types.count);
    ncs_free_data(&data);
}

ncs_free(ncs);
ncs_compress_cleanup();
```

### Streaming API

For processing large or compressed files without loading everything into memory:

```c
#include <ncs_stream.h>

// From a memory buffer
ncs_mem_reader_t mr;
ncs_mem_reader_init(&mr, payload_data, payload_len);
ncs_reader_t reader = ncs_reader_from_mem(&mr);

// Or from a compressed file (block-at-a-time Oodle decompression)
ncs_decompress_reader_t dr;
ncs_decompress_reader_init(&dr, body, body_len, expected_size);
ncs_reader_t reader = ncs_reader_from_decompress(&dr);

// Parse through the reader
ncs_stream_result_t result;
if (ncs_stream_parse(&reader, &result) == 0) {
    printf("Records: %zu\n", result.data.count);
    ncs_stream_result_free(&result);
}

ncs_decompress_reader_free(&dr);
```

## NCS Format Overview

NCS files store game configuration data (items, currencies, progression, etc.) in a structured binary format:

1. **Container header** (16 bytes) - Magic, flags, sizes (absent in raw payloads)
2. **Payload header** (16 bytes) - Entry count, string byte count
3. **Header strings** - Type name (e.g., "capital", "inv")
4. **Type code table** - Format codes (e.g., "abijl") + bit matrix mapping type indices to codes
5. **String blocks** - Up to 3 blocks of null-terminated strings (values, kinds, keys)
6. **Binary section** - Bit-packed type table + records:
   - **Type table**: Per-type flags (kind: null/value/array/struct) and code masks
   - **Records**: 2-bit opcodes (end/null/node/ref) with string keys and typed nodes
   - **Nodes**: Recursive structure - values (strings, asset paths), arrays, or structs

## Documentation

- [docs/BUILD.md](docs/BUILD.md) - Build instructions
- [docs/API.md](docs/API.md) - Library API reference
- [docs/BINARY_SECTION_FINDINGS.md](docs/BINARY_SECTION_FINDINGS.md) - Reverse engineering notes
- [CONTRIBUTING.md](CONTRIBUTING.md) - Development guidelines

## License

BSD 2-Clause. See [LICENSE](LICENSE).
