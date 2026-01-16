# ncs.c - NCS File Parser

Minimal C implementation for parsing Borderlands 4 NCS (Nexus Config Store) files.

## Purpose

Reverse engineer the NCS binary format through empirical analysis. Fresh C perspective after bl4 Rust project stalled on complex formats.

## Building

```bash
make
```

## Usage

```bash
# Parse with audit report
./ncs --audit report.log file.bin

# Show all strings
./ncs -a file.bin

# Parse with specific string count
./ncs -n 3341 file.bin

# Show help
./ncs -h
```

## Understanding Status

**Real Understanding: 53.7%** (as of 2026-01-15)

Confidence breakdown for inv0.bin (161,188 bytes):

| Level | Bytes | % | Status |
|-------|-------|---|--------|
| **HIGH** | 76,316 | 47.3% | String table (fully understood as lookup) |
| **MEDIUM** | 10,211 | 6.3% | Header, deps, metadata, schemas (1,197 entries) |
| **LOW** | 74,660 | 46.3% | Tail data (schemas known, decoder pending) |
| **VERY_LOW** | 0 | 0.0% | Nothing! |

### What We Know

- [x] 16-byte header (two uint64 values, purpose unclear)
- [x] Type name extraction (inv, itempoollist, etc.)
- [x] Dependencies section (inv only, names extracted)
- [x] Format marker detection (3-byte pattern before format code)
- [x] Format code extraction (abcehijl, abhij, etc.)
- [x] Metadata section (28 bytes, contains inline entry names)
- [x] String table parsing (null-terminated, lookup table for binary)
- [x] **Bit-packed first entry** (161 bytes, 12-bit indices, LSB-first)
- [x] **Entry schemas section** (9,780 bytes, 1,197 entry metadata)
  - Format: `00 <name_idx> <bit_width_bytes> ...`
  - Entry names: "ammo_assaultrifle", "firmware_aspect_heating_up", etc.
  - Bit-width bytes define how to decode tail section
- [x] **Tail section structure** (74,660 bytes, bit-packed entry data)
  - Schemas known, decoder not yet implemented

### What We Don't Know

- [ ] How to decode tail section using schemas (implementation pending)
- [ ] Nested object representation in bit-packed data
- [ ] Array/list encoding
- [ ] Format code meaning (field type schema? parser flags?)
- [ ] Metadata section purpose (inline entry name shortcuts?)

## Key Discoveries

### Critical Finding: Bit-Packed Encoding (2026-01-15)

For 2 months we thought bytes like 0x61='a', 0x62='b' were TAG markers. **Wrong.** They're parts of **bit-packed 12-bit string indices**.

```python
# For 3341 strings: ceil(log2(3341)) = 12 bits per index
# LSB-first bit reading across byte boundaries

bytes: 00 b8 41 00 f0 02 51 00
indices: [2048, 1051, 0, 47, 81, ...]
strings: ["part_secondary_elem...", "150", "Ammo", ...]
```

See `docs/BINARY_SECTION_FINDINGS.md` for full analysis.

### Binary Section Structure (DECODED)

Three distinct parts:
1. **Bit-packed first entry** (161 bytes): Complete first entry as 12-bit string indices
2. **Entry schemas** (9,780 bytes): Metadata for 1,197 entries
   - Format: `00 <name_index> <bit_width_spec>`
   - Example: `00 0e 2c 41 46` = entry "ammo_assaultrifle" with 3 fields
3. **Tail data** (74,660 bytes): Bit-packed data for those 1,197 entries
   - Read using schemas from section 2
   - ~95% size match validates schema theory

### Why bl4 Rust Project Failed

Their `document.rs` has parsers for simple formats (abjx, abij, abhj) but complex formats like "abcehijl" fall through to generic handler that only dumps strings. They have the bit-reader code but don't use it for inv files.

## Test Files

```
/home/polar/Documents/Borderlands 4/ncsdata/pakchunk0-Windows_0_P/Nexus-Data-inv0.bin
- Size: 161,188 bytes
- Type: inv
- Format: abcehijl
- Strings: 3,341 (12 bits/index)
- Binary offset: 0x12b2b
```

## Documentation

- `docs/BINARY_SECTION_FINDINGS.md` - Detailed reverse engineering notes
- `README.md` - This file

## Next Steps

1. Map 107 bit-packed indices to "ammo" entry fields (compare to JSON)
2. Understand how nested objects are encoded in bit stream
3. Parse structured section (0x28-separated entries)
4. Implement full binary section decoder
5. Extract all records from all entries
