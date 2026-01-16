#!/bin/bash
# Survey ALL NCS format types

echo "=== COMPREHENSIVE NCS FORMAT SURVEY ==="
echo "Analyzing all NCS files..."
echo

OUTPUT="/tmp/ncs_comprehensive_survey.txt"
> "$OUTPUT"

find "/home/polar/Documents/Borderlands 4/ncsdata" -name "*.bin" -type f | while read f; do
    filename=$(basename "$f")
    ./ncs "$f" 2>&1 | awk -v fname="$filename" '
        /^Type name:/ { type=$3; gsub(/['\''()]/, "", type) }
        /^Format code:/ { format=$3; gsub(/['\''()]/, "", format) }
        /^File size:/ { size=$3 }
        /^String count:/ { strings=$3 }
        END {
            if (type != "" && format != "") {
                printf "%s\t%s\t%s\t%s\t%s\n", type, format, size, strings, fname
            }
        }
    ' >> "$OUTPUT"
done

echo "Survey complete. Generating report..."
echo

# Group by type name
echo "=== FORMAT TYPES BY TYPE NAME ==="
cat "$OUTPUT" | awk -F'\t' '{print $1}' | sort | uniq -c | sort -rn | head -20

echo
echo "=== FORMAT CODES BY FREQUENCY ==="
cat "$OUTPUT" | awk -F'\t' '{print $2}' | sort | uniq -c | sort -rn

echo
echo "=== UNIQUE TYPE + FORMAT COMBINATIONS ==="
cat "$OUTPUT" | awk -F'\t' '{printf "%-30s %s\n", $1, $2}' | sort | uniq

echo
echo "=== SAMPLE FILES PER TYPE (first occurrence) ==="
cat "$OUTPUT" | sort -t$'\t' -k1,1 -u | awk -F'\t' '{printf "%-30s %-10s %10s bytes  %5s strings  %s\n", $1, $2, $3, $4, $5}'

echo
echo "Full data saved to: $OUTPUT"
