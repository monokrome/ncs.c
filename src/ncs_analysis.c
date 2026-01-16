#include "ncs.h"
#include <stdio.h>
#include <string.h>

void ncs_print_dependencies(const ncs_file_t *ncs) {
    if (!ncs || ncs->deps.count == 0) return;

    printf("\n=== Dependencies Section ===\n");
    printf("Offset: 0x%zx - 0x%zx (%zu bytes)\n",
           ncs->deps.start_offset, ncs->deps.end_offset,
           ncs->deps.end_offset - ncs->deps.start_offset);
    printf("Count: %zu\n\n", ncs->deps.count);

    for (size_t i = 0; i < ncs->deps.count; i++) {
        printf("  [%2zu] %s\n", i + 1, ncs->deps.deps[i]);
    }
}

void ncs_print_format_marker(const ncs_file_t *ncs) {
    if (!ncs || ncs->header.marker.offset == 0) return;

    printf("\n=== Format Prefix Marker ===\n");
    printf("Offset: 0x%zx\n", ncs->header.marker.offset);
    printf("Bytes: %02x %02x %02x\n",
           ncs->header.marker.marker[0],
           ncs->header.marker.marker[1],
           ncs->header.marker.marker[2]);
}

void ncs_print_metadata(const ncs_file_t *ncs) {
    if (!ncs || ncs->header.metadata.size == 0) return;

    printf("\n=== Metadata Section ===\n");
    printf("Offset: 0x%zx\n", ncs->header.metadata.offset);
    printf("Size: %zu bytes\n\n", ncs->header.metadata.size);

    /* Show as hex */
    printf("Hex: ");
    for (size_t i = 0; i < ncs->header.metadata.size && i < 64; i++) {
        printf("%02x ", ncs->header.metadata.data[i]);
        if ((i + 1) % 16 == 0 && i + 1 < ncs->header.metadata.size) {
            printf("\n     ");
        }
    }
    if (ncs->header.metadata.size > 64) {
        printf("... (%zu more bytes)", ncs->header.metadata.size - 64);
    }
    printf("\n");
}

void ncs_print_binary_tags(const ncs_file_t *ncs, int limit) {
    if (!ncs || ncs->binary.tag_count == 0) return;

    printf("\n=== Binary Section Tags ===\n");
    printf("Offset: 0x%zx\n", ncs->binary.offset);
    printf("Size: %zu bytes\n", ncs->binary.size);
    printf("Tag count: %zu\n\n", ncs->binary.tag_count);

    /* Count tags by type */
    size_t tag_counts[256] = {0};
    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        tag_counts[(uint8_t)ncs->binary.tags[i].type]++;
    }

    printf("Tag distribution:\n");
    for (int t = 0; t < 256; t++) {
        if (tag_counts[t] > 0 && ncs_is_valid_tag(t, ncs->header.format_code)) {
            printf("  %s: %zu occurrences\n",
                   ncs_tag_name((ncs_tag_type_t)t), tag_counts[t]);
        }
    }

    if (limit > 0) {
        size_t show_count = limit < (int)ncs->binary.tag_count ?
                            (size_t)limit : ncs->binary.tag_count;

        printf("\nFirst %zu tags:\n", show_count);
        for (size_t i = 0; i < show_count; i++) {
            ncs_tag_t *tag = &ncs->binary.tags[i];
            printf("  [%5zu] @0x%06zx: %s\n",
                   i, tag->offset, ncs_tag_name(tag->type));
        }

        if (ncs->binary.tag_count > (size_t)limit) {
            printf("  ... (%zu more tags)\n",
                   ncs->binary.tag_count - limit);
        }
    }
}

void ncs_print_section_map(const ncs_file_t *ncs) {
    if (!ncs) return;

    printf("\n=== File Section Map ===\n");
    printf("Total file size: %zu bytes (0x%zx)\n\n", ncs->size, ncs->size);

    size_t pos = 0;

    /* Header */
    printf("  0x%06zx - 0x%06zx  Header (16 bytes)\n", pos, pos + 16);
    pos = 16;

    /* Type name */
    size_t type_end = ncs->header.type_offset + strlen(ncs->header.type_name) + 1;
    printf("  0x%06zx - 0x%06zx  Type Name: \"%s\"\n",
           ncs->header.type_offset, type_end, ncs->header.type_name);

    /* Dependencies (if any) */
    if (ncs->deps.count > 0) {
        printf("  0x%06zx - 0x%06zx  Dependencies (%zu entries)\n",
               ncs->deps.start_offset, ncs->deps.end_offset, ncs->deps.count);
    }

    /* Format marker */
    if (ncs->header.marker.offset > 0) {
        printf("  0x%06zx - 0x%06zx  Format Marker (3 bytes)\n",
               ncs->header.marker.offset, ncs->header.marker.offset + 3);
    }

    /* Format code */
    size_t fmt_end = ncs->header.format_offset + strlen(ncs->header.format_code);
    printf("  0x%06zx - 0x%06zx  Format Code: \"%s\"\n",
           ncs->header.format_offset, fmt_end, ncs->header.format_code);

    /* Metadata */
    if (ncs->header.metadata.size > 0) {
        printf("  0x%06zx - 0x%06zx  Metadata (%zu bytes)\n",
               ncs->header.metadata.offset,
               ncs->header.metadata.offset + ncs->header.metadata.size,
               ncs->header.metadata.size);
    }

    /* String table */
    printf("  0x%06zx - 0x%06zx  String Table (%zu strings)\n",
           ncs->header.string_table_offset,
           ncs->header.binary_offset,
           ncs->strings.count);

    /* Binary section */
    printf("  0x%06zx - 0x%06zx  Binary Section (%zu bytes, %zu tags)\n",
           ncs->binary.offset,
           ncs->size,
           ncs->binary.size,
           ncs->binary.tag_count);

    /* Calculate percentages */
    double string_pct = (double)(ncs->header.binary_offset -
                                  ncs->header.string_table_offset) / ncs->size * 100;
    double binary_pct = (double)ncs->binary.size / ncs->size * 100;

    printf("\nSection sizes:\n");
    printf("  String table: %.1f%%\n", string_pct);
    printf("  Binary data:  %.1f%%\n", binary_pct);
}

void ncs_analyze_complete(const ncs_file_t *ncs) {
    if (!ncs) return;

    printf("=================================================\n");
    printf("       COMPLETE NCS FILE ANALYSIS\n");
    printf("=================================================\n");

    ncs_print_header(ncs);
    ncs_print_section_map(ncs);
    ncs_print_dependencies(ncs);
    ncs_print_format_marker(ncs);
    ncs_print_metadata(ncs);

    printf("\n=== String Table ===\n");
    printf("String count: %zu\n", ncs->strings.count);
    printf("(Use -a flag to show all strings)\n");

    ncs_print_binary_tags(ncs, 50);

    /* Extract serial indices from binary data */
    if (strcmp(ncs->header.type_name, "inv") == 0) {
        ncs_extract_serial_indices(ncs);
    }

    printf("\n=================================================\n");
}
