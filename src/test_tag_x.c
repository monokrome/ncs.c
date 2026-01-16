/**
 * TAG_X Parser Test Program
 *
 * Tests TAG_X parsing on abjx format files
 */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <ncs_file.bin>\n", argv[0]);
        return 1;
    }

    // Load NCS file
    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) {
        fprintf(stderr, "Failed to load file: %s\n", argv[1]);
        return 1;
    }

    // Parse header
    if (ncs_parse_header(ncs) != 0) {
        fprintf(stderr, "Failed to parse header\n");
        ncs_free(ncs);
        return 1;
    }

    printf("=================================================\n");
    printf("TAG_X Parser Test\n");
    printf("=================================================\n\n");

    printf("File: %s\n", argv[1]);
    printf("Type: %s\n", ncs->header.type_name);
    printf("Format: %s\n\n", ncs->header.format_code);

    // Check if format contains TAG_X
    if (strchr(ncs->header.format_code, 'x') == NULL) {
        printf("Format '%s' does not contain TAG_X (0x78)\n", ncs->header.format_code);
        printf("This test requires an 'abjx' format file.\n");
        ncs_free(ncs);
        return 0;
    }

    // Parse strings (0 = auto-detect binary section boundary)
    ncs_parse_strings(ncs, 0);

    printf("Searching for TAG_X instances in binary section...\n\n");

    // Find binary section start
    size_t binary_start = ncs->header.binary_offset;
    printf("DEBUG: binary_offset from header = 0x%zx\n", ncs->header.binary_offset);
    printf("DEBUG: string_table_offset = 0x%zx\n", ncs->header.string_table_offset);
    printf("DEBUG: file size = 0x%zx\n", ncs->size);

    if (binary_start == 0) {
        // Try to find it
        binary_start = ncs->header.string_table_offset + 100;
        printf("DEBUG: using fallback offset 0x%zx\n", binary_start);
    }

    printf("\nBinary section starts at: 0x%zx\n\n", binary_start);

    // Scan for TAG_X instances
    size_t pos = binary_start;
    size_t tag_x_count = 0;
    size_t max_to_show = 50;

    while (pos < ncs->size && tag_x_count < max_to_show) {
        if (ncs->data[pos] == 0x78) {
            ncs_tag_x_t tag;
            size_t bytes_read = ncs_parse_tag_x(ncs, pos, &tag);

            if (bytes_read > 0) {
                printf("-------------------------------------------\n");
                printf("TAG_X #%zu\n", tag_x_count + 1);
                ncs_print_tag_x(&tag, stdout);

                ncs_free_tag_x(&tag);
                tag_x_count++;

                pos += bytes_read;
            } else {
                pos++;
            }
        } else {
            pos++;
        }
    }

    printf("=================================================\n");
    printf("Found %zu TAG_X instances (showing first %zu)\n", tag_x_count, max_to_show);
    printf("=================================================\n");

    ncs_free(ncs);
    return 0;
}
