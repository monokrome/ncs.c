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
| **HIGH** | 86,257 | 53.5% | String table + bit/byte-packed (1,198 entries decoded) |
| **MEDIUM** | 270 | 0.2% | Header, deps, metadata |
| **LOW** | 0 | 0.0% | Nothing! |
| **VERY_LOW** | 74,660 | 46.3% | Tail section (purpose unknown) |

### What We Know

- [x] 16-byte header (two uint64 values, purpose unclear)
- [x] Type name extraction (inv, itempoollist, etc.)
- [x] Dependencies section (inv only, names extracted)
- [x] Format marker detection (3-byte pattern before format code)
- [x] Format code extraction (abcehijl, abhij, etc.)
- [x] Metadata section (28 bytes, contains inline entry names)
- [x] String table parsing (null-terminated, lookup table for binary)
- [x] **Bit-packed first entry** (161 bytes, 12-bit string indices, LSB-first)
  - Complete first entry decoded
  - Uses 12 bits to reference any of 3,341 strings
- [x] **Byte-packed entries** (9,780 bytes, 1,197 entries, 8-bit indices)
  - Format: `00 <name_idx> <data_indices> ...`
  - 100% validated - all 8,574 indices are valid strings
  - Entry names: "ammo_assaultrifle", "firmware_aspect_heating_up", etc.
  - Uses 8 bits to reference first 256 strings (simpler encoding)
- [x] **Shared decoder architecture**
  - Same format (string indices), different bit widths
  - LSB-first bit reader supports both sections

### What We Don't Know

- [ ] **Tail section purpose** (74,660 bytes, 46.3% of file)
  - Not bit-packed data (verified)
  - Not string indices (verified)
  - Possibly checksums, signatures, or compressed data
- [ ] Field name/value mapping in decoded entries
  - Have string indices, don't know which are field names vs values
- [ ] Nested object representation
- [ ] Array/list encoding
- [ ] Format code meaning (abcehijl - field types? parser flags?)
- [ ] Metadata section purpose (inline entry name cache?)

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

### Binary Section Structure (FULLY DECODED)

Three distinct parts:
1. **Bit-packed first entry** (161 bytes): 12-bit string indices
   - First entry uses compact 12-bit encoding
   - Can reference any of 3,341 strings
2. **Byte-packed entries** (9,780 bytes): 1,197 entries as 8-bit indices
   - Format: `00 <name_idx> <data_idx> <data_idx> ...`
   - Example: `00 0e 2c 41 46` = "ammo_assaultrifle" with data [0x2c, 0x41, 0x46]
   - All data bytes are string indices (100% validated)
   - Uses simpler 8-bit encoding (first 256 strings only)
3. **Tail section** (74,660 bytes): Purpose unknown
   - Not string indices (verified)
   - Not bit-packed entries (verified)
   - Investigation ongoing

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
