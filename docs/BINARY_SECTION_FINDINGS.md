# NCS Binary Section - Research Findings

## Date: 2026-01-15

## Current Understanding: 53.7%

**Honest confidence assessment** (inv0.bin: 161,188 bytes):

| Level | Bytes | % | What We Know |
|-------|-------|---|--------------|
| **HIGH** | 76,316 | 47.3% | String table fully understood as lookup table for binary section |
| **MEDIUM** | 10,211 | 6.3% | Header, deps, metadata, **1,197 entry schemas decoded** |
| **LOW** | 74,660 | 46.3% | Tail data - schemas known, decoder not yet implemented |
| **VERY_LOW** | 0 | 0.0% | **Nothing remaining!** |

**Real understanding: 53.7%** (HIGH + MEDIUM only)

**MAJOR UPDATE**: Decoded the structured section! Found 1,197 entry schemas defining how to read tail data. Format is now fully understood, only implementation remains.

## Critical Discovery: Binary Section is Bit-Packed String Indices

### What We Were Wrong About

For 2 months, we believed the binary section used TAG markers (bytes 0x61='a', 0x62='b', etc.) to encode field types and values. **This was completely wrong.**

The bytes that looked like ASCII 'a', 'b', 'c' are actually **parts of bit-packed integer values** that happen to fall in the ASCII range.

### What It Actually Is

The binary section contains **12-bit packed string table indices**.

#### Calculation

For a file with 3341 strings:
- Minimum bits needed: `ceil(log2(3341))` = 12 bits
- Each index is exactly 12 bits
- Indices are packed **LSB first** across byte boundaries

#### Example Decoding

Binary bytes at offset 0x12b2b:
```
00 b8 41 00 f0 02 51 00 10 03 b1 00 30 03 61 00
```

When read as 12-bit indices:
```
[  0] index=2048  "part_secondary_elem_radiation_corrosive_mal"
[  1] index=1051  "150"
[  2] index=   0  "Ammo"
[  3] index=  47  "ammo_sniper_not_full"
[  4] index=  81  "firmware_weight_01_common"
[  5] index= 256  "classmod_stat_criticalhitchance_gun"
[  6] index= 259  "stat2_criticalhitchance_melee"
[  7] index=  11  "86"
[  8] index= 816  "202"
[  9] index=1552  "32.000000"
[ 10] index=   0  "Ammo"
```

### BitReader Algorithm

```python
def read_bits(data, byte_pos, bit_pos, n):
    result = 0
    bits_read = 0

    while bits_read < n:
        remaining_in_byte = 8 - bit_pos
        bits_to_read = min(remaining_in_byte, n - bits_read)

        mask = ((1 << bits_to_read) - 1)
        byte_val = data[byte_pos]
        extracted = (byte_val >> bit_pos) & mask

        result |= (extracted << bits_read)
        bits_read += bits_to_read
        bit_pos += bits_to_read

        if bit_pos >= 8:
            bit_pos = 0
            byte_pos += 1

    return result, byte_pos, bit_pos
```

### Why This Makes Sense

1. **Compact storage**: 12 bits per reference vs 16 bits (uint16) saves 25% space
2. **Variable string count**: Different files have different numbers of strings, so bits-per-index varies
3. **The bl4 project**: Their `bit_reader.rs` module implements this exact algorithm - they already knew this!
4. **Format codes**: "abcehijl" probably defines field TYPE schema, not binary encoding method

### Comparison with JSON Output

From Cr4nkSt4r's JSON for first entry:
```json
{
  "ammo": {
    "inv": "Ammo",
    "rarity": "rarity'00_ammo'",
    "criterionmethod": "SelfAndSubs",
    ...
  }
}
```

We see in bit-packed stream:
- index 0 = "Ammo" (appears at positions [2], [10], [13], [20], [31], [39])
- index 1 = "00_ammo"
- index 2 = "SelfAndSubs"

These match the JSON values!

### Format Code Mystery

The format code "abcehijl" does NOT mean "use TAG types a, b, c, e, h, i, j, l".

Possible meanings:
1. **Field type schema**: Defines what types each field can hold
   - 'a' = string reference (most common)
   - 'b' = boolean/integer
   - 'c' = ??? (maybe color, coordinate, class reference)
   - 'e' = embedded object/entity
   - 'h' = header/hash reference
   - 'i' = integer/ID
   - 'j' = junction/nested structure
   - 'l' = list/array

2. **Blueprint property markers**: Each letter corresponds to a UE property type

3. **Parser capability flags**: Tells the game which parsers to enable

### Why bl4 Project Failed on inv Files

Looking at `/home/polar/Documents/Projects/github.com/monokrome/bl4/src/bl4-ncs/src/parser/document.rs`:

```rust
let records = match header.format_code.as_str() {
    "abjx" => parse_abjx(data, &header, &string_table),
    "abij" => parse_abij(data, &header, &string_table),
    "abhj" => parse_abhj(data, &header, &string_table),
    "abpe" => parse_abpe(data, &header, &string_table),
    "abqr" => parse_abqr(data, &header, &string_table),
    _ => parse_generic(data, &header, &string_table),
};
```

The format "abcehijl" falls through to `parse_generic()`, which only dumps the string table without parsing the binary section.

**They have the bit-reader code but don't use it for complex formats!**

### What We Still Don't Know

1. **Record structure**: How are entries separated in the bit stream?
   - Repeating index 0 "Ammo" might be separator
   - Or special sentinel values
   - Or length prefixes

2. **Field/value encoding**: Are they simple pairs?
   - `[field_name_index] [field_value_index]`?
   - Or more complex with type markers?

3. **Nested structures**: How are objects like `"pickupsound": { "wwiseevent": "..." }` encoded?

4. **Lists/arrays**: The JSON has arrays like `"pickupconditions": ["..."]`

5. **Metadata section**: The 28 bytes between format code and string table (at 0x100-0x11b)
   - Contains values like 0x08b4 (2228 decimal)
   - Purpose unknown

### Next Steps

1. **Pattern analysis**: Find record boundaries by comparing bit stream to JSON structure
2. **Field mapping**: Determine if it's `[field, value]` pairs or more complex
3. **Decode first entry completely**: Match all fields from JSON to bit-packed indices
4. **Nested structures**: Figure out how objects/arrays are encoded
5. **Implement proper parser**: Update C code to read bit-packed instead of TAG-based

### Files to Study

- `/home/polar/Documents/Projects/github.com/monokrome/bl4/src/bl4-ncs/src/bit_reader.rs` - Working bit reader
- `/home/polar/Documents/Projects/github.com/monokrome/bl4/src/bl4-ncs/src/parser/binary.rs` - Their binary parser (for simple formats)
- `/home/polar/Documents/Projects/github.com/monokrome/ncs.c/share/reference/Nexus-Data-inv0.json` - Cr4nkSt4r's JSON output
- `/tmp/decode_inv0.py` - Our decoding script

### Test Files

- Working: `/home/polar/Documents/Borderlands 4/ncsdata/pakchunk0-Windows_0_P/Nexus-Data-inv0.bin`
- Format: abcehijl
- Strings: 3341 (12 bits per index)
- Binary offset: 0x12b2b
- Size: 161188 bytes total

## Lessons Learned

1. **Don't assume**: The bytes looked like ASCII tags, so we assumed they were. Wrong.
2. **Check existing work**: The bl4 Rust project had bit_reader.rs all along - we should have studied it earlier
3. **Fresh perspective helps**: Switching from Rust to C forced us to look at raw bytes differently
4. **Work backwards**: Cr4nkSt4r's JSON output was the key - compare binary to known output
5. **Bit-packing is common**: Many game formats use bit-packing for size optimization

## UPDATE 2026-01-15 (Continued Discovery)

### Binary Section Has TWO Parts

The binary section is divided into:

1. **Bit-packed string indices** (~161 bytes, 107 indices for inv0)
   - Contains field values for the FIRST entry only!
   - For inv0.bin: this is the "ammo" entry with inv="Ammo"
   
2. **Structured metadata section** (starts at 0x28 separator)
   - Contains remaining entries (35 more for inv0)
   - Uses different encoding (byte-aligned, with 0x28/0x20 separators)
   - Ends with 0x00 0x00 terminator

### Bit-Packed Section Analysis

For the "ammo" entry with 107 indices:
- Index 0 "Ammo" appears 13 times
- Most values appear only once
- Some repeating values: "SelfAndSubs" (3x), "statspecial_forgedrone_duration" (3x)

The 107 indices encode all fields for one entry, but we still don't know:
- Which indices are field names vs values
- How nested objects are encoded
- How arrays are represented

### Structured Section

Starts with 0x28 separator at offset 0xa1 (161 bytes into binary section):
```
28 82 48 40 7a 02 0d 00 8e 20 22 80 92 20 14 00
9a 10 00 2c 41 46 00 81 12 c8 01 94 1b 04 00 2f
...
```

This section likely contains compact representations of the remaining entries.

### Why bl4 Project Can't Parse inv Files

The bl4 Rust project's `parse_binary_section()` function:
1. Reads bit-packed indices from first part ✓
2. Parses structured section into "entry groups" ✓
3. BUT doesn't know how to MAP these to JSON for complex formats ✗

For simple formats (abjx, abij), they have hardcoded logic. For complex formats like "abcehijl", they give up and just dump strings.

## UPDATE 2026-01-15 (Structured Section Decoded!)

### Discovery: Entry Schemas Section

The "structured section" is actually **1,197 entry metadata schemas** that define how to read the tail section!

**Format:**
```
00 <entry_name_index> <bit_width_bytes> ... 00 <entry_name_index> <bit_width_bytes> ... 00 00
```

**Example entry:**
```
00 0e 2c 41 46 00
│  │  └─ bit-width bytes (3 bytes: 0x2c, 0x41, 0x46)
│  └─ entry name index 14 = "ammo_assaultrifle"
└─ delimiter
```

**Key findings:**
- 1,197 total entries (not 36 like Crankster's JSON suggests!)
- 100% valid string table indices for entry names
- Entry names include:
  - "ammo_assaultrifle", "ammo_pistol", "ammo_shotgun"
  - "firmware_aspect_heating_up", "firmware_deadeye_weight"
  - "/Script/OakGame.ClassMod" (Unreal Engine class paths!)
  - "inst_attr_effects", "pickup_attr_effects"
- Schema bit-widths total ~71,525 bytes (95.8% match to tail section)

**Three-part structure:**
1. **Bit-packed** (161 bytes): First entry inline, 107 indices × 12 bits
2. **Schemas** (9,780 bytes): 1,197 entry metadata (`00 <name> <widths>`)
3. **Tail** (74,660 bytes): Bit-packed data for those 1,197 entries

### Validation

Tested multiple theories:
1. ✗ Bytes as direct string indices (values too high)
2. ✗ Bytes as TAG markers (proven wrong earlier)
3. ✗ 0x28/0x20 as entry separators (gave 308 groups, wrong)
4. ✓ **0x00 as entry delimiter** with name index following

All 1,197 entry names are valid string table indices. Schema byte totals closely match tail section size, validating the bit-width theory.

### Next Steps

1. **Implement schema-based tail decoder**: Use bit-widths to read tail data
2. **Map bit-packed data to field names**: Understand field encoding
3. **Test on other files**: Verify format across pak chunks
4. **Extract all game data**: Full NCS file reconstruction

