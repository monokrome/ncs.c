#!/usr/bin/env python3
"""
Comprehensive TAG_X analysis tool
Analyzes TAG_X (0x78) patterns across multiple abjx format files
"""

import sys
import struct
from pathlib import Path
from collections import defaultdict, Counter

def find_format_code(data):
    """Find the format code in the file"""
    # Look for null-terminated string after type name
    pos = 0x11  # Type name usually starts here
    # Skip type name
    while pos < len(data) and data[pos] != 0:
        pos += 1
    pos += 1  # Skip null

    # Look for format code (typically "abjx", "abij", etc.)
    for i in range(pos, min(pos + 100, len(data) - 10)):
        if data[i:i+4] == b'abjx':
            return 'abjx', i
        elif data[i:i+4] == b'abij':
            return 'abij', i
    return None, None

def find_binary_section(data, format_code_offset):
    """Find where binary section starts"""
    # String table typically starts shortly after format code
    # Binary section starts after all strings

    # Simple heuristic: look for first occurrence of valid tag after offset
    tags = [0x61, 0x62, 0x6a, 0x78]  # a, b, j, x

    # Search from ~100 bytes after format code
    search_start = format_code_offset + 100

    for i in range(search_start, len(data) - 100):
        if data[i] in tags:
            # Check if this looks like start of binary section
            # (multiple tags nearby)
            tag_count = sum(1 for j in range(i, min(i+50, len(data))) if data[j] in tags)
            if tag_count >= 3:
                return i
    return None

def analyze_tag_x_instances(data, binary_start):
    """Find all TAG_X instances and analyze their structure"""
    tags = {0x61: 'TAG_A', 0x62: 'TAG_B', 0x6a: 'TAG_J', 0x78: 'TAG_X'}

    binary_data = data[binary_start:]
    tag_x_instances = []

    for i in range(len(binary_data) - 30):
        if binary_data[i] == 0x78:
            # Find next tag
            next_tag_pos = None
            next_tag_type = None

            for j in range(i + 1, min(i + 50, len(binary_data))):
                if binary_data[j] in tags:
                    next_tag_pos = j
                    next_tag_type = binary_data[j]
                    break

            if next_tag_pos:
                size = next_tag_pos - i
                tag_data = binary_data[i:next_tag_pos]

                tag_x_instances.append({
                    'offset': binary_start + i,
                    'size': size,
                    'data': tag_data,
                    'next_tag': next_tag_type,
                    'byte1': tag_data[1] if len(tag_data) > 1 else None,
                    'byte2': tag_data[2] if len(tag_data) > 2 else None,
                })

    return tag_x_instances

def analyze_byte1_encoding(instances):
    """Analyze byte 1 to determine encoding scheme"""
    byte1_to_size = defaultdict(list)

    for inst in instances:
        if inst['byte1'] is not None:
            byte1_to_size[inst['byte1']].append(inst['size'])

    print("\nByte 1 → Size correlation:")
    print(f"{'Byte 1':<10} {'Sizes':<30} {'Pattern':<20}")
    print("-" * 70)

    for byte1 in sorted(byte1_to_size.keys()):
        sizes = byte1_to_size[byte1]
        size_counts = Counter(sizes)
        size_str = ", ".join(f"{s}x{c}" for s, c in sorted(size_counts.items()))

        # Check for pattern
        pattern = ""
        if len(size_counts) == 1:
            pattern = "FIXED SIZE"
        elif byte1 & 0x80:
            pattern = "HIGH BIT SET"

        print(f"0x{byte1:02x} ({byte1:3d})  {size_str:<30} {pattern:<20}")

def analyze_varint_hypothesis(instances):
    """Test if byte 1 uses varint encoding"""
    print("\n=== Variable-Length Integer (Varint) Hypothesis ===\n")

    for i, inst in enumerate(instances[:20]):
        if inst['byte1'] is None:
            continue

        byte1 = inst['byte1']
        size = inst['size']
        data = inst['data']

        # Try to decode as varint
        varint_bits = []
        pos = 1
        value = 0

        while pos < len(data):
            byte = data[pos]
            varint_bits.append(byte & 0x7F)
            value = (value << 7) | (byte & 0x7F)

            if not (byte & 0x80):  # No continuation bit
                break
            pos += 1

        print(f"[{i:2d}] Size={size:2d}, Byte1=0x{byte1:02x}, Data={data[:10].hex(' ')}")
        print(f"     Varint decode: value={value}, bytes_used={pos}")

def main():
    if len(sys.argv) < 2:
        print("Usage: analyze_tag_x.py <file1.bin> [file2.bin ...]")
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

        # Find format code
        format_code, fmt_offset = find_format_code(data)
        if format_code != 'abjx':
            print(f"  Skipping - format is '{format_code}', not 'abjx'")
            continue

        print(f"  Format: {format_code} at offset 0x{fmt_offset:x}")

        # Find binary section
        binary_start = find_binary_section(data, fmt_offset)
        if not binary_start:
            print(f"  Could not find binary section")
            continue

        print(f"  Binary section starts at: 0x{binary_start:x}")

        # Analyze TAG_X instances
        instances = analyze_tag_x_instances(data, binary_start)
        print(f"  Found {len(instances)} TAG_X instances")

        if instances:
            # Show size distribution
            sizes = [inst['size'] for inst in instances]
            size_counts = Counter(sizes)
            print(f"  Size distribution: {dict(size_counts)}")

            all_instances.extend(instances)

    if not all_instances:
        print("\nNo TAG_X instances found!")
        return

    print(f"\n{'='*80}")
    print(f"COMBINED ANALYSIS ({len(all_instances)} total TAG_X instances)")
    print(f"{'='*80}")

    # Overall size distribution
    sizes = [inst['size'] for inst in all_instances]
    size_counts = Counter(sizes)
    print(f"\nOverall size distribution:")
    for size in sorted(size_counts.keys()):
        count = size_counts[size]
        pct = count / len(all_instances) * 100
        print(f"  {size:3d} bytes: {count:4d} instances ({pct:5.1f}%)")

    # Byte 1 analysis
    analyze_byte1_encoding(all_instances)

    # Varint hypothesis
    analyze_varint_hypothesis(all_instances)

    # Export raw data for further analysis
    output_file = "/tmp/tag_x_data.txt"
    with open(output_file, 'w') as f:
        f.write("offset,size,byte1,byte2,next_tag,hex_data\n")
        for inst in all_instances:
            hex_data = inst['data'].hex()
            f.write(f"{inst['offset']},{inst['size']},0x{inst['byte1']:02x},0x{inst['byte2']:02x},0x{inst['next_tag']:02x},{hex_data}\n")

    print(f"\nRaw data exported to: {output_file}")

if __name__ == '__main__':
    main()
