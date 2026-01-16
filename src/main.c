#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void print_usage(const char *prog_name) {
    printf("Usage: %s [options] <ncs-file>\n", prog_name);
    printf("\nOptions:\n");
    printf("  -a, --all-strings      Show all strings (default: first/last 20)\n");
    printf("  -n, --num-strings N    Parse exactly N strings\n");
    printf("  --audit <logfile>      Enable audit logging and write to file\n");
    printf("  -h, --help             Show this help message\n");
    printf("\nExamples:\n");
    printf("  %s file.bin                    # Parse and show basic info\n", prog_name);
    printf("  %s -a file.bin                 # Show all strings\n", prog_name);
    printf("  %s -n 3341 file.bin            # Parse exactly 3341 strings\n", prog_name);
    printf("  %s --audit report.log file.bin # Generate audit report\n", prog_name);
}

int main(int argc, char *argv[]) {
    const char *filename = NULL;
    const char *audit_logfile = NULL;
    int show_all_strings = 0;
    size_t max_strings = 0;  /* 0 = auto-detect */

    /* Parse arguments */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--all-strings") == 0) {
            show_all_strings = 1;
        } else if (strcmp(argv[i], "-n") == 0 || strcmp(argv[i], "--num-strings") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Error: -n requires a number\n");
                return 1;
            }
            max_strings = (size_t)atoi(argv[i]);
        } else if (strcmp(argv[i], "--audit") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Error: --audit requires a filename\n");
                return 1;
            }
            audit_logfile = argv[i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "Error: Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        } else {
            filename = argv[i];
        }
    }

    if (!filename) {
        fprintf(stderr, "Error: No input file specified\n");
        print_usage(argv[0]);
        return 1;
    }

    /* Enable audit logging if requested */
    if (audit_logfile) {
        ncs_audit_enable();
    }

    /* Load and parse file */
    ncs_file_t *ncs = ncs_load(filename);
    if (!ncs) {
        fprintf(stderr, "Error: Failed to load file: %s\n", filename);
        return 1;
    }

    if (ncs_parse_header(ncs) != 0) {
        fprintf(stderr, "Error: Failed to parse header\n");
        ncs_free(ncs);
        return 1;
    }

    ncs_parse_format_marker(ncs);
    ncs_parse_dependencies(ncs);

    if (ncs_parse_strings(ncs, max_strings) != 0) {
        fprintf(stderr, "Error: Failed to parse strings\n");
        ncs_free(ncs);
        return 1;
    }

    ncs_parse_metadata(ncs);

    if (ncs_parse_binary(ncs) != 0) {
        fprintf(stderr, "Error: Failed to parse binary section\n");
        ncs_free(ncs);
        return 1;
    }

    /* Print basic information */
    ncs_print_header(ncs);

    /* Print strings */
    ncs_print_strings(ncs, show_all_strings);

    /* Print audit report if enabled */
    if (audit_logfile) {
        printf("\n");
        ncs_audit_report(ncs->size);
    }

    ncs_free(ncs);
    return 0;
}
