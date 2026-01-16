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

**Real Understanding: 47.5%** (as of 2026-01-15)

Confidence breakdown for inv0.bin (161,188 bytes):

| Level | Bytes | % | Status |
|-------|-------|---|--------|
| **HIGH** | 76,316 | 47.3% | String table (fully understood as lookup) |
| **MEDIUM** | 270 | 0.2% | Header, dependencies, metadata (partial) |
| **LOW** | 161 | 0.1% | Bit-packed indices (can decode, grammar unknown) |
| **VERY_LOW** | 84,440 | 52.4% | Structured section (encoding barely known) |

### What We Know

- [x] 16-byte header (two uint64 values, purpose unclear)
- [x] Type name extraction (inv, itempoollist, etc.)
- [x] Dependencies section (inv only, names extracted)
- [x] Format marker detection (3-byte pattern before format code)
- [x] Format code extraction (abcehijl, abhij, etc.)
- [x] Metadata section (28 bytes, contains inline entry names)
- [x] String table parsing (null-terminated, lookup table for binary)
- [x] Bit-packed section (12-bit string indices, LSB-first)

### What We Don't Know

- [ ] Binary section grammar (how indices map to fields)
- [ ] Structured section encoding (0x28-separated entries)
- [ ] Nested object representation
- [ ] Array/list encoding
- [ ] Format code meaning (field type schema? parser flags?)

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

### Binary Section Structure

Two distinct parts:
1. **Bit-packed** (~161 bytes): First entry's field values as 12-bit indices
2. **Structured** (~84KB): Remaining entries with 0x28/0x20 separators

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
