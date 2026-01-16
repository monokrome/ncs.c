#!/usr/bin/env python3
"""
Analyze TAG_X binary patterns to decode structure
"""

import sys
from pathlib import Path
from collections import Counter, defaultdict

def load_tag_x_data(filepath):
    """Load TAG_X instances from CSV"""
    instances = []

    with open(filepath, 'r') as f:
        lines = f.readlines()[1:]  # Skip header

        for line in lines:
            if not line.strip():
                continue

            parts = line.strip().split(',')
            if len(parts) < 6:
                continue

            offset = int(parts[0])
            size = int(parts[1])
            byte1 = int(parts[2], 16)
            byte2 = int(parts[3], 16)
            next_tag = int(parts[4], 16)
            hex_data = parts[5]
            ascii_data = parts[6] if len(parts) > 6 else ""

            # Convert hex string to bytes
            data = bytes.fromhex(hex_data)

            instances.append({
                'offset': offset,
                'size': size,
                'byte1': byte1,
                'byte2': byte2,
                'next_tag': next_tag,
                'data': data,
                'ascii': ascii_data
            })

    return instances

def find_common_patterns(instances, pattern_length=5):
    """Find repeated byte patterns"""
    patterns = Counter()

    for inst in instances:
        if len(inst['data']) >= pattern_length + 1:  # +1 for TAG_X marker
            # Extract pattern after TAG_X marker
            pattern = inst['data'][1:pattern_length+1]
            patterns[pattern] += 1

    print(f"\nMost common {pattern_length}-byte patterns (after TAG_X marker):")
    for pattern, count in patterns.most_common(10):
        pct = count / len(instances) * 100
        print(f"  {pattern.hex(' ')}: {count:3d} instances ({pct:5.1f}%)")

def analyze_by_byte1(instances):
    """Group instances by byte 1 value"""
    by_byte1 = defaultdict(list)

    for inst in instances:
        by_byte1[inst['byte1']].append(inst)

    print(f"\n{'='*80}")
    print("ANALYSIS BY BYTE 1:")
    print(f"{'='*80}\n")

    for byte1 in sorted(by_byte1.keys()):
        insts = by_byte1[byte1]
        sizes = [inst['size'] for inst in insts]
        size_counts = Counter(sizes)

        char = chr(byte1) if 32 <= byte1 <= 126 else '?'
        print(f"\nByte 1 = 0x{byte1:02x} ('{char}'): {len(insts)} instances")
        print(f"  Sizes: {dict(size_counts)}")

        # Show first few hex patterns
        print(f"  First 3 patterns:")
        for i, inst in enumerate(insts[:3]):
            # Show bytes 1-10 after TAG_X
            pattern = inst['data'][1:11].hex(' ')
            print(f"    [{i}] {pattern}")

def check_varint_hypothesis(instances):
    """Check if byte sequence uses variable-length integer encoding"""
    print(f"\n{'='*80}")
    print("VARINT/LEB128 HYPOTHESIS:")
    print(f"{'='*80}\n")

    for i, inst in enumerate(instances[:15]):
        if inst['size'] < 3:
            continue

        data = inst['data'][1:]  # Skip TAG_X marker

        # Try to decode as LEB128
        value = 0
        shift = 0
        bytes_used = 0

        for byte in data:
            value |= (byte & 0x7F) << shift
            shift += 7
            bytes_used += 1

            if not (byte & 0x80):  # No continuation bit
                break

        print(f"[{i:2d}] Size={inst['size']:2d} Bytes={data[:5].hex(' '):<14} " +
              f"LEB128: value={value:8d} bytes_used={bytes_used}")

def analyze_size_encoding(instances):
    """Check if size is encoded in the first few bytes"""
    print(f"\n{'='*80}")
    print("SIZE ENCODING HYPOTHESIS:")
    print(f"{'='*80}\n")

    print(f"{'Actual':<8} {'Byte1':<8} {'Byte2':<8} {'B1&0x7F':<10} " +
          f"{'B2&0x7F':<10} {'B1|B2':<10} {'Pattern'}")
    print("-" * 80)

    for inst in instances[:30]:
        if inst['size'] < 3:
            print(f"{inst['size']:<8} {inst['byte1']:02x}      {inst['byte2']:02x}      " +
                  f"-         -         -         (too short)")
            continue

        data = inst['data'][1:]

        byte1 = data[0]
        byte2 = data[1]
        b1_masked = byte1 & 0x7F
        b2_masked = byte2 & 0x7F
        combined = (byte1 << 8) | byte2

        pattern = data[:6].hex(' ')

        print(f"{inst['size']:<8} {byte1:02x}      {byte2:02x}      " +
              f"{b1_masked:<10} {b2_masked:<10} {combined:<10} {pattern}")

def main():
    filepath = "/tmp/tag_x_valid.txt"

    if not Path(filepath).exists():
        print(f"File not found: {filepath}")
        print("Run extract_valid_tag_x.py first!")
        sys.exit(1)

    instances = load_tag_x_data(filepath)
    print(f"Loaded {len(instances)} TAG_X instances\n")

    # Find common patterns
    find_common_patterns(instances, 5)
    find_common_patterns(instances, 8)

    # Analyze by byte 1
    analyze_by_byte1(instances)

    # Test encoding hypotheses
    check_varint_hypothesis(instances)
    analyze_size_encoding(instances)

if __name__ == '__main__':
    main()
