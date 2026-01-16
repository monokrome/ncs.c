/**
 * TAG_X Parser Implementation
 *
 * TAG_X (0x78) uses boundary-terminated variable-length encoding.
 * Structure: [0x78][data...] where data continues until next tag.
 *
 * Data types:
 * 1. String enums: ASCII identifiers (e.g., "t_B", "p", "_Vo")
 * 2. Numeric parameters: Null byte followed by null-separated numbers
 * 3. Named identifiers: Underscore-prefixed IDs (e.g., "_01_123_56_")
 */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// Valid tag bytes
static const uint8_t VALID_TAGS[] = {
    0x61, 0x62, 0x63, 0x65, 0x66,
    0x68, 0x69, 0x6a, 0x6c, 0x78
};

static bool is_valid_tag(uint8_t byte) {
    for (size_t i = 0; i < sizeof(VALID_TAGS); i++) {
        if (byte == VALID_TAGS[i]) {
            return true;
        }
    }
    return false;
}

static bool is_printable_ascii(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        uint8_t c = data[i];
        // Allow null, printable ASCII, and common whitespace
        if (c != 0 && !isprint(c) && c != '\n' && c != '\r' && c != '\t') {
            return false;
        }
    }
    return true;
}

size_t ncs_parse_tag_x(const ncs_file_t *ncs, size_t pos, ncs_tag_x_t *tag) {
    if (pos >= ncs->size || ncs->data[pos] != 0x78) {
        return 0;
    }

    tag->offset = pos;
    pos++; // Skip TAG_X marker

    // Find next valid tag to determine size
    size_t data_start = pos;
    size_t data_end = pos;

    while (data_end < ncs->size) {
        if (is_valid_tag(ncs->data[data_end])) {
            break;
        }
        data_end++;
    }

    tag->size = data_end - data_start;
    if (tag->size == 0) {
        tag->type = TAG_X_EMPTY;
        tag->data = NULL;
        return 1; // Just the TAG_X marker
    }

    // Allocate and copy data
    tag->data = malloc(tag->size + 1); // +1 for null terminator
    if (!tag->data) {
        return 0;
    }
    memcpy(tag->data, ncs->data + data_start, tag->size);
    tag->data[tag->size] = '\0'; // Null terminate for string operations

    // Determine data type
    if (tag->data[0] == 0x00) {
        tag->type = TAG_X_NUMERIC_PARAMS;
    } else if (is_printable_ascii(tag->data, tag->size)) {
        // Check if it's an identifier (starts with underscore or letter)
        if (tag->data[0] == '_' || isalpha(tag->data[0])) {
            tag->type = TAG_X_STRING;
        } else {
            tag->type = TAG_X_BINARY;
        }
    } else {
        tag->type = TAG_X_BINARY;
    }

    return 1 + tag->size; // TAG_X marker + data
}

void ncs_decode_tag_x_string(const ncs_tag_x_t *tag, char *output, size_t output_size) {
    if (!tag || !tag->data || tag->type != TAG_X_STRING) {
        if (output_size > 0) {
            output[0] = '\0';
        }
        return;
    }

    // Copy up to first null or end
    size_t copy_len = 0;
    while (copy_len < tag->size && copy_len < output_size - 1) {
        if (tag->data[copy_len] == '\0') {
            break;
        }
        output[copy_len] = tag->data[copy_len];
        copy_len++;
    }
    output[copy_len] = '\0';
}

size_t ncs_decode_tag_x_numeric_params(const ncs_tag_x_t *tag, double *values, size_t max_values) {
    if (!tag || !tag->data || tag->type != TAG_X_NUMERIC_PARAMS) {
        return 0;
    }

    size_t count = 0;
    size_t pos = 0;

    // Skip leading null byte
    if (tag->data[pos] == 0x00) {
        pos++;
    }

    while (pos < tag->size && count < max_values) {
        // Find next null-terminated string
        size_t str_start = pos;
        while (pos < tag->size && tag->data[pos] != '\0') {
            pos++;
        }

        if (pos > str_start) {
            // Parse number
            char *endptr;
            double value = strtod((char*)&tag->data[str_start], &endptr);
            values[count++] = value;
        }

        // Skip null terminator
        if (pos < tag->size) {
            pos++;
        }
    }

    return count;
}

void ncs_print_tag_x(const ncs_tag_x_t *tag, FILE *out) {
    if (!tag) {
        return;
    }

    fprintf(out, "TAG_X @ offset 0x%zx, size %zu bytes\n", tag->offset, tag->size);

    switch (tag->type) {
        case TAG_X_EMPTY:
            fprintf(out, "  Type: Empty\n");
            break;

        case TAG_X_STRING: {
            char str[256];
            ncs_decode_tag_x_string(tag, str, sizeof(str));
            fprintf(out, "  Type: String\n");
            fprintf(out, "  Value: \"%s\"\n", str);
            break;
        }

        case TAG_X_NUMERIC_PARAMS: {
            double values[32];
            size_t count = ncs_decode_tag_x_numeric_params(tag, values, 32);
            fprintf(out, "  Type: Numeric Parameters\n");
            fprintf(out, "  Values: [");
            for (size_t i = 0; i < count; i++) {
                fprintf(out, "%.6f", values[i]);
                if (i < count - 1) {
                    fprintf(out, ", ");
                }
            }
            fprintf(out, "]\n");
            break;
        }

        case TAG_X_BINARY:
            fprintf(out, "  Type: Binary\n");
            fprintf(out, "  Hex: ");
            for (size_t i = 0; i < tag->size && i < 32; i++) {
                fprintf(out, "%02x ", tag->data[i]);
            }
            if (tag->size > 32) {
                fprintf(out, "...");
            }
            fprintf(out, "\n");
            break;
    }
}

void ncs_free_tag_x(ncs_tag_x_t *tag) {
    if (tag && tag->data) {
        free(tag->data);
        tag->data = NULL;
    }
}
