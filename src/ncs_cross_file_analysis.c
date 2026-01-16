#define _POSIX_C_SOURCE 200809L
#include "ncs.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>

/* Cross-file analysis to decode unknown bytes by finding patterns across multiple files */

static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

/* Analyze header values across files */
typedef struct {
    char *filename;
    uint64_t header1;
    uint64_t header2;
    size_t file_size;
    size_t tag_count;
    size_t string_count;
    char *type_name;
    char *format_code;
} file_header_info_t;

void analyze_headers_cross_file(const char *dir_path) {
    printf("\n=== Cross-File Header Analysis ===\n\n");
    printf("Analyzing header values across multiple NCS files to find correlations...\n\n");

    DIR *dir = opendir(dir_path);
    if (!dir) {
        fprintf(stderr, "Failed to open directory: %s\n", dir_path);
        return;
    }

    file_header_info_t files[100] = {0};
    size_t file_count = 0;

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && file_count < 100) {
        if (strstr(entry->d_name, ".bin") == NULL) continue;

        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir_path, entry->d_name);

        ncs_file_t *ncs = ncs_load(path);
        if (!ncs) continue;

        if (ncs_parse_header(ncs) == 0) {
            files[file_count].filename = strdup(entry->d_name);
            files[file_count].header1 = ncs->header.header1;
            files[file_count].header2 = ncs->header.header2;
            files[file_count].file_size = ncs->size;
            files[file_count].type_name = strdup(ncs->header.type_name ? ncs->header.type_name : "");
            files[file_count].format_code = strdup(ncs->header.format_code ? ncs->header.format_code : "");

            ncs_parse_strings(ncs, 0);
            ncs_parse_binary(ncs);

            files[file_count].string_count = ncs->strings.count;
            files[file_count].tag_count = ncs->binary.tag_count;

            file_count++;
        }

        ncs_free(ncs);
    }

    closedir(dir);

    printf("Analyzed %zu files\n\n", file_count);

    /* Check correlations */
    printf("Checking Header1 correlations:\n");
    printf("  With file size: ");
    int size_corr = 1;
    for (size_t i = 0; i < file_count; i++) {
        if ((uint64_t)files[i].file_size != files[i].header1) {
            size_corr = 0;
            break;
        }
    }
    printf("%s\n", size_corr ? "PERFECT MATCH (header1 = file_size)" : "No direct correlation");

    printf("  With tag count: ");
    int tag_corr = 1;
    for (size_t i = 0; i < file_count; i++) {
        if ((uint64_t)files[i].tag_count != files[i].header1) {
            tag_corr = 0;
            break;
        }
    }
    printf("%s\n", tag_corr ? "PERFECT MATCH" : "No direct correlation");

    printf("\nChecking Header2 correlations:\n");
    printf("  With string count: ");
    int str_corr = 1;
    for (size_t i = 0; i < file_count; i++) {
        if ((uint64_t)files[i].string_count != files[i].header2) {
            str_corr = 0;
            break;
        }
    }
    printf("%s\n", str_corr ? "PERFECT MATCH" : "No direct correlation");

    /* Show examples */
    printf("\nFirst 10 files:\n");
    printf("%-40s %16s %16s %10s %8s %8s\n",
           "Filename", "Header1", "Header2", "Size", "Tags", "Strings");
    printf("%-40s %16s %16s %10s %8s %8s\n",
           "----------------------------------------", "----------------", "----------------",
           "----------", "--------", "--------");

    for (size_t i = 0; i < file_count && i < 10; i++) {
        printf("%-40s %16lx %16lx %10zu %8zu %8zu\n",
               files[i].filename,
               files[i].header1,
               files[i].header2,
               files[i].file_size,
               files[i].tag_count,
               files[i].string_count);
    }

    /* Cleanup */
    for (size_t i = 0; i < file_count; i++) {
        free(files[i].filename);
        free(files[i].type_name);
        free(files[i].format_code);
    }
}

/* Analyze TAG_A byte 1-4 patterns - do they represent field names/types? */
void decode_tag_a_context_bytes(const ncs_file_t *ncs) {
    if (!ncs || !ncs->data) return;

    printf("\n=== Decoding TAG_A Context Bytes (bytes 1-4) ===\n\n");

    uint8_t *data = ncs->data;

    /* Collect all TAG_A instances with their string values */
    typedef struct {
        uint32_t context;
        char *string;
        size_t offset;
    } tag_a_entry_t;

    tag_a_entry_t *entries = malloc(sizeof(tag_a_entry_t) * 10000);
    size_t entry_count = 0;

    for (size_t i = 0; i < ncs->binary.tag_count && entry_count < 10000; i++) {
        if (ncs->binary.tags[i].type != TAG_A) continue;

        size_t pos = ncs->binary.tags[i].offset;
        if (pos + 6 >= ncs->size) continue;

        uint32_t context = read_u32_le(data, pos + 1);
        uint8_t str_idx = data[pos + 5];

        if (str_idx < ncs->strings.count && ncs->strings.strings[str_idx]) {
            entries[entry_count].context = context;
            entries[entry_count].string = ncs->strings.strings[str_idx];
            entries[entry_count].offset = pos;
            entry_count++;
        }
    }

    /* Try to decode context bytes as bitfields */
    printf("Analyzing %zu TAG_A entries for bitfield patterns...\n\n", entry_count);

    if (entry_count == 0) {
        printf("No TAG_A entries found\n");
        free(entries);
        return;
    }

    /* Check if high byte is constant */
    uint8_t high_byte_first = (entries[0].context >> 24) & 0xFF;
    int high_byte_constant = 1;
    for (size_t i = 1; i < entry_count; i++) {
        if (((entries[i].context >> 24) & 0xFF) != high_byte_first) {
            high_byte_constant = 0;
            break;
        }
    }

    if (high_byte_constant) {
        printf("High byte (bits 24-31): CONSTANT = 0x%02x across all TAG_A\n", high_byte_first);
    } else {
        /* Count unique high byte values */
        uint8_t high_bytes[256] = {0};
        size_t high_byte_counts[256] = {0};
        size_t unique_high = 0;

        for (size_t i = 0; i < entry_count; i++) {
            uint8_t hb = (entries[i].context >> 24) & 0xFF;
            int found = 0;
            for (size_t j = 0; j < unique_high; j++) {
                if (high_bytes[j] == hb) {
                    high_byte_counts[j]++;
                    found = 1;
                    break;
                }
            }
            if (!found && unique_high < 256) {
                high_bytes[unique_high] = hb;
                high_byte_counts[unique_high] = 1;
                unique_high++;
            }
        }

        printf("High byte (bits 24-31): %zu unique values\n", unique_high);
        for (size_t i = 0; i < unique_high && i < 10; i++) {
            printf("  0x%02x: %zu occurrences\n", high_bytes[i], high_byte_counts[i]);
        }
    }

    /* Check mid-high byte */
    printf("\nBits 16-23 analysis:\n");
    uint8_t mid_bytes[256] = {0};
    size_t mid_byte_counts[256] = {0};
    size_t unique_mid = 0;

    for (size_t i = 0; i < entry_count; i++) {
        uint8_t mb = (entries[i].context >> 16) & 0xFF;
        int found = 0;
        for (size_t j = 0; j < unique_mid; j++) {
            if (mid_bytes[j] == mb) {
                mid_byte_counts[j]++;
                found = 1;
                break;
            }
        }
        if (!found && unique_mid < 256) {
            mid_bytes[unique_mid] = mb;
            mid_byte_counts[unique_mid] = 1;
            unique_mid++;
        }
    }

    printf("  %zu unique values\n", unique_mid);
    for (size_t i = 0; i < unique_mid && i < 10; i++) {
        printf("  0x%02x: %zu occurrences\n", mid_bytes[i], mid_byte_counts[i]);
    }

    /* Low word (bits 0-15) */
    printf("\nLow word (bits 0-15) analysis:\n");
    uint16_t low_words[1000];
    size_t low_word_counts[1000];
    size_t unique_low = 0;

    for (size_t i = 0; i < entry_count && unique_low < 1000; i++) {
        uint16_t lw = entries[i].context & 0xFFFF;
        int found = 0;
        for (size_t j = 0; j < unique_low; j++) {
            if (low_words[j] == lw) {
                low_word_counts[j]++;
                found = 1;
                break;
            }
        }
        if (!found && unique_low < 1000) {
            low_words[unique_low] = lw;
            low_word_counts[unique_low] = 1;
            unique_low++;
        }
    }

    printf("  %zu unique values (showing top 10)\n", unique_low);

    /* Sort by count */
    for (size_t i = 0; i < unique_low && i < 10; i++) {
        for (size_t j = i + 1; j < unique_low; j++) {
            if (low_word_counts[j] > low_word_counts[i]) {
                uint16_t tmp_w = low_words[i];
                size_t tmp_c = low_word_counts[i];
                low_words[i] = low_words[j];
                low_word_counts[i] = low_word_counts[j];
                low_words[j] = tmp_w;
                low_word_counts[j] = tmp_c;
            }
        }
    }

    for (size_t i = 0; i < unique_low && i < 10; i++) {
        printf("  0x%04x: %zu occurrences\n", low_words[i], low_word_counts[i]);
    }

    printf("\nTrying to decode semantic meaning from string patterns:\n");

    /* Group by context and look for string patterns */
    for (size_t ctx_idx = 0; ctx_idx < 5 && ctx_idx < unique_low; ctx_idx++) {
        uint32_t test_context = (entries[0].context & 0xFFFF0000) | low_words[ctx_idx];

        printf("\nContext pattern 0x%08x:\n", test_context);
        printf("  Strings: ");

        int shown = 0;
        for (size_t i = 0; i < entry_count && shown < 5; i++) {
            if (entries[i].context == test_context) {
                printf("\"%s\" ", entries[i].string);
                shown++;
            }
        }
        printf("\n");
    }

    free(entries);
}

void ncs_cross_file_analysis(const char *dir_path) {
    if (!dir_path) {
        dir_path = "/home/polar/Documents/Borderlands 4/ncsdata/pakchunk0-Windows_0_P";
    }

    analyze_headers_cross_file(dir_path);

    /* Load one file for detailed TAG_A analysis */
    char test_file[512];
    snprintf(test_file, sizeof(test_file), "%s/Nexus-Data-inv0.bin", dir_path);

    ncs_file_t *ncs = ncs_load(test_file);
    if (ncs) {
        ncs_parse_header(ncs);
        ncs_parse_strings(ncs, 0);
        ncs_parse_binary(ncs);

        decode_tag_a_context_bytes(ncs);

        ncs_free(ncs);
    }
}
