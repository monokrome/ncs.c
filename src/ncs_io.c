#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ncs_file_t *ncs_load(const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror("Failed to open file");
        return NULL;
    }

    /* Get file size */
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (file_size < 0) {
        perror("Failed to get file size");
        fclose(fp);
        return NULL;
    }

    /* Allocate NCS structure */
    ncs_file_t *ncs = calloc(1, sizeof(ncs_file_t));
    if (!ncs) {
        perror("Failed to allocate NCS structure");
        fclose(fp);
        return NULL;
    }

    /* Allocate and read file data */
    ncs->data = malloc(file_size);
    if (!ncs->data) {
        perror("Failed to allocate file buffer");
        free(ncs);
        fclose(fp);
        return NULL;
    }

    size_t bytes_read = fread(ncs->data, 1, file_size, fp);
    fclose(fp);

    if (bytes_read != (size_t)file_size) {
        fprintf(stderr, "Failed to read entire file\n");
        free(ncs->data);
        free(ncs);
        return NULL;
    }

    ncs->size = file_size;

    return ncs;
}

void ncs_free(ncs_file_t *ncs) {
    if (!ncs) return;

    if (ncs->data) free(ncs->data);
    if (ncs->header.type_name) free(ncs->header.type_name);
    if (ncs->header.format_code) free(ncs->header.format_code);
    if (ncs->header.metadata.data) free(ncs->header.metadata.data);

    /* Free dependencies */
    if (ncs->deps.deps) {
        for (size_t i = 0; i < ncs->deps.count; i++) {
            if (ncs->deps.deps[i]) free(ncs->deps.deps[i]);
        }
        free(ncs->deps.deps);
    }

    /* Free strings */
    if (ncs->strings.strings) {
        for (size_t i = 0; i < ncs->strings.count; i++) {
            if (ncs->strings.strings[i]) free(ncs->strings.strings[i]);
        }
        free(ncs->strings.strings);
    }
    if (ncs->strings.offsets) free(ncs->strings.offsets);

    /* Free lookup table */
    if (ncs->lookup_table.entries) free(ncs->lookup_table.entries);

    /* Free binary tags */
    if (ncs->binary.tags) free(ncs->binary.tags);

    free(ncs);
}

void ncs_print_hex(const uint8_t *data, size_t offset, size_t length) {
    for (size_t i = 0; i < length; i += 16) {
        printf("  %06zx: ", offset + i);

        /* Hex bytes */
        for (size_t j = 0; j < 16; j++) {
            if (i + j < length) {
                printf("%02x ", data[offset + i + j]);
            } else {
                printf("   ");
            }
        }

        printf(" |");

        /* ASCII representation */
        for (size_t j = 0; j < 16 && i + j < length; j++) {
            uint8_t byte = data[offset + i + j];
            printf("%c", (byte >= 32 && byte < 127) ? byte : '.');
        }

        printf("|\n");
    }
}
