#!/usr/bin/env python3
"""
Extract TAG_X instances from valid tag boundary positions
Properly parses tag sequences to avoid false positives
"""

import sys
import struct
from pathlib import Path
from collections import Counter

# Tag sizes (all tags except TAG_X have fixed sizes)
TAG_SIZES = {
    0x61: 6,   # TAG_A
    0x62: 5,   # TAG_B
    0x63: 5,   # TAG_C
    0x65: 1,   # TAG_E
    0x66: 28,  # TAG_F
    0x68: 1,   # TAG_H
    0x69: 5,   # TAG_I
    0x6a: 1,   # TAG_J
    0x6c: 1,   # TAG_L
    # 0x78 (TAG_X) - variable length, that's what we're trying to decode
}

def find_format_code(data):
    """Find the format code in the file"""
    pos = 0x11
    while pos < len(data) and data[pos] != 0:
        pos += 1
    pos += 1

    for i in range(pos, min(pos + 100, len(data) - 10)):
        if data[i:i+4] == b'abjx':
            return 'abjx', i
        elif data[i:i+4] == b'abij':
            return 'abij', i
    return None, None

def find_string_table_end(data, format_offset):
    """Find where string table ends and binary section begins"""
    # Look for null byte followed by tag byte
    search_start = format_offset + 50

    for i in range(search_start, len(data) - 10):
        if data[i] == 0:  # Null terminator
            next_byte = data[i + 1]
            if next_byte in TAG_SIZES or next_byte == 0x78:
                return i + 1
    return None

def extract_tag_x_sequential(data, binary_start):
    """
    Parse tags sequentially from binary section.
    When we hit TAG_X (0x78), find next valid tag to determine size.
    """
    tag_x_instances = []
    pos = binary_start

    while pos < len(data) - 1:
        tag_byte = data[pos]

        if tag_byte == 0x78:
            # Found TAG_X at valid position
            # Find next tag to determine size
            next_tag_pos = None

            # Search for next valid tag byte
            for search_pos in range(pos + 1, min(pos + 100, len(data))):
                if data[search_pos] in TAG_SIZES or data[search_pos] == 0x78:
                    # Verify this looks like a real tag position
                    # (Not in the middle of string data or numbers)
                    next_tag_pos = search_pos
                    break

            if next_tag_pos:
                size = next_tag_pos - pos
                tag_data = data[pos:next_tag_pos]

                tag_x_instances.append({
                    'offset': pos,
                    'size': size,
                    'data': tag_data,
                    'next_tag': data[next_tag_pos],
                    'byte1': tag_data[1] if len(tag_data) > 1 else None,
                    'byte2': tag_data[2] if len(tag_data) > 2 else None,
                })

                # Advance to next tag
                pos = next_tag_pos
            else:
                # Couldn't find next tag, skip this byte
                pos += 1

        elif tag_byte in TAG_SIZES:
            # Known fixed-size tag, skip it
            pos += TAG_SIZES[tag_byte]
        else:
            # Unknown byte, advance carefully
            pos += 1

    return tag_x_instances

def analyze_tag_x_structure(instances):
    """Analyze TAG_X structure to understand encoding"""
    print(f"\n{'='*80}")
    print(f"TAG_X STRUCTURE ANALYSIS ({len(instances)} instances)")
    print(f"{'='*80}\n")

    # Size distribution
    sizes = [inst['size'] for inst in instances]
    size_counts = Counter(sizes)
    print("Size distribution:")
    for size in sorted(size_counts.keys())[:20]:
        count = size_counts[size]
        pct = count / len(instances) * 100
        print(f"  {size:3d} bytes: {count:4d} instances ({pct:5.1f}%)")

    # Check if data is ASCII strings
    print("\n" + "="*80)
    print("STRING HYPOTHESIS - First 20 instances:")
    print("="*80 + "\n")

    for i, inst in enumerate(instances[:20]):
        data = inst['data'][1:]  # Skip TAG_X marker

        # Try to decode as ASCII
        try:
            # Find null terminator
            null_pos = data.find(b'\x00')
            if null_pos > 0:
                string_part = data[:null_pos].decode('ascii')
                remainder = data[null_pos+1:]
                print(f"[{i:2d}] Size={inst['size']:2d} String=\"{string_part}\" Remainder={remainder.hex(' ')[:40]}")
            else:
                # No null terminator, try decoding whole thing
                string_part = data.decode('ascii', errors='replace')
                print(f"[{i:2d}] Size={inst['size']:2d} Data=\"{string_part}\" (no null)")
        except:
            # Not ASCII, show hex
            print(f"[{i:2d}] Size={inst['size']:2d} Hex={data.hex(' ')[:60]}")

    # Byte 1 analysis
    print("\n" + "="*80)
    print("BYTE 1 ANALYSIS:")
    print("="*80 + "\n")

    byte1_counts = Counter(inst['byte1'] for inst in instances if inst['byte1'] is not None)
    for byte1, count in byte1_counts.most_common(20):
        pct = count / len(instances) * 100
        is_printable = 32 <= byte1 <= 126
        char = chr(byte1) if is_printable else '?'
        print(f"  0x{byte1:02x} ('{char}'): {count:4d} instances ({pct:5.1f}%)")

def main():
    if len(sys.argv) < 2:
        print("Usage: extract_valid_tag_x.py <file.bin> [file2.bin ...]")
        sys.exit(1)

    all_instances = []

    for filepath in sys.argv[1:]:
        path = Path(filepath)
        if not path.exists():
            print(f"File not found: {filepath}")
            continue

        print(f"\n{'='*80}")
        print(f"Analyzing: {path.name}")
        print(f"{'='*80}")

        data = path.read_bytes()

        # Find format
        format_code, fmt_offset = find_format_code(data)
        if format_code != 'abjx':
            print(f"  Skipping - format is '{format_code}', not 'abjx'")
            continue

        print(f"  Format: {format_code} at offset 0x{fmt_offset:x}")

        # Find binary section
        binary_start = find_string_table_end(data, fmt_offset)
        if not binary_start:
            print(f"  Could not find binary section")
            continue

        print(f"  Binary section starts at: 0x{binary_start:x}")

        # Extract TAG_X using sequential parsing
        instances = extract_tag_x_sequential(data, binary_start)
        print(f"  Found {len(instances)} TAG_X instances")

        all_instances.extend(instances)

    if not all_instances:
        print("\nNo TAG_X instances found!")
        return

    # Analyze all instances
    analyze_tag_x_structure(all_instances)

    # Export for further analysis
    output_file = "/tmp/tag_x_valid.txt"
    with open(output_file, 'w') as f:
        f.write("offset,size,byte1,byte2,next_tag,hex_data,ascii_attempt\n")
        for inst in all_instances:
            hex_data = inst['data'].hex()

            # Try ASCII decode
            try:
                ascii_data = inst['data'][1:].decode('ascii', errors='replace')
                ascii_data = ascii_data.replace('\n', '\\n').replace('\r', '\\r')
            except:
                ascii_data = ""

            # Handle missing bytes
            byte1_str = f"0x{inst['byte1']:02x}" if inst['byte1'] is not None else ""
            byte2_str = f"0x{inst['byte2']:02x}" if inst['byte2'] is not None else ""

            f.write(f"{inst['offset']},{inst['size']},{byte1_str},{byte2_str},0x{inst['next_tag']:02x},{hex_data},{ascii_data}\n")

    print(f"\nValid TAG_X data exported to: {output_file}")

if __name__ == '__main__':
    main()
