# ncs.c - NCS File Parser

Minimal C implementation for parsing Borderlands 4 NCS (Nexus Config Store) files.

## Purpose

Iteratively reverse engineer and document the NCS binary format through hands-on parsing in C.

## Building

```bash
make
```

## Usage

```bash
# Complete analysis - parse EVERY section
./ncs -f file.bin

# Show section map
./ncs -m file.bin

# Parse with exact string count (for inv files)
./ncs -n 18393 /path/to/inv4.bin

# Full analysis with all strings
./ncs -f -a -n 18393 inv4.bin

# Show help
./ncs -h
```

## Current Features

### Complete File Parsing
- [x] Parse 16-byte header (two 64-bit values)
- [x] Extract type name (e.g., "inv", "itempoollist")
- [x] **Parse dependencies section** (inv format: 39 slot types)
- [x] **Parse format prefix marker** (e.g., `09 0f 00`, `05 08 00`)
- [x] Detect format code (e.g., "abcefhijl", "abhij")
- [x] **Parse metadata section** (complete hex dump)
- [x] Parse null-terminated string table
- [x] **Parse binary section with tag detection**
- [x] **Tag-based binary analysis** (all 9 tag types)

### Analysis Features
- [x] **Complete section map** (byte-level breakdown)
- [x] **Tag distribution statistics** (count per tag type)
- [x] Auto-detect binary section boundary
- [x] Manual string count specification (-n flag)
- [x] Hex dump binary section
- [x] Full analysis mode (-f flag)

### Verified Parsing
- [x] **inv4.bin**: 1.48MB, 18,393 strings, 21,805 tags
- [x] **ItemPoolList0.bin**: 37KB, 629 strings, 152 tags

## Verified Results

**inv4.bin:**
- Header 1: `0x0000000000000029` (41)
- Header 2: `0x00000000000001E8` (488)
- Type name: `inv` at offset 0x11
- Format code: `abcefhijl` at offset 0x1FB
- String table: starts at 0x225
- String count: 18,393 (exact)
- Binary section: starts at 0x7B72E

**ItemPoolList0.bin:**
- Header 1: `0x0000000000000002` (2)
- Header 2: `0x000000000000000E` (14)
- Type name: `itempoollist` at offset 0x11
- Format code: `abhij` at offset 0x21
- String table: starts at 0x3B
- String count: 629 (auto-detected)

## Project Structure

```
ncs.c/
├── Makefile
├── README.md
├── include/
│   └── ncs.h          # Header definitions
└── src/
    ├── main.c         # CLI interface
    ├── ncs_io.c       # File I/O operations
    └── ncs_parser.c   # Parsing logic
```

## Next Steps

- [ ] Parse dependencies section (inv format only)
- [ ] Parse format prefix bytes
- [ ] Parse metadata section
- [ ] Decode tag-based binary section
- [ ] Extract serial indices
- [ ] Parse boss drop mappings
