#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void print_usage(const char *prog_name) {
    printf("Usage: %s [options] <ncs-file>\n", prog_name);
    printf("\nOptions:\n");
    printf("  -a, --all-strings      Show all strings (default: first/last 20)\n");
    printf("  -n, --num-strings N    Parse exactly N strings\n");
    printf("  -x, --hex              Show hex dump of binary section (first 256 bytes)\n");
    printf("  -d, --decode [N]       Decode binary tag structures (default: 50 tags)\n");
    printf("  -s, --structure        Analyze tag structure patterns across all tag types\n");
    printf("  --deep                 Deep parse - understand what every byte means\n");
    printf("  -f, --full             Full analysis - parse everything\n");
    printf("  -m, --map              Show section map only\n");
    printf("  -p, --parts            Analyze and count unique part names\n");
    printf("  --tsv <output>         Export data to TSV (tab-separated values)\n");
    printf("  --tsv-strings <output> Export string table to TSV\n");
    printf("  --audit <logfile>      Enable audit logging and write to file\n");
    printf("  -h, --help             Show this help message\n");
    printf("\nExamples:\n");
    printf("  %s file.bin                    # Parse with auto string count\n", prog_name);
    printf("  %s -n 18393 inv4.bin           # Parse exactly 18393 strings\n", prog_name);
    printf("  %s -f file.bin                 # Complete analysis of all sections\n", prog_name);
    printf("  %s -d 100 file.bin             # Decode first 100 binary tags\n", prog_name);
    printf("  %s -p -n 18393 inv4.bin        # Analyze unique part names\n", prog_name);
    printf("  %s --tsv data.tsv file.bin     # Export to TSV format\n", prog_name);
    printf("  %s --tsv-strings strings.tsv file.bin  # Export string table\n", prog_name);
}

int main(int argc, char *argv[]) {
    const char *filename = NULL;
    const char *tsv_output = NULL;
    const char *tsv_strings_output = NULL;
    const char *audit_logfile = NULL;
    int show_all_strings = 0;
    int show_hex = 0;
    int decode_tags = 0;
    int decode_limit = 50;  /* Default: decode 50 tags */
    int analyze_structure = 0;
    int deep_parse = 0;
    int full_analysis = 0;
    int map_only = 0;
    int analyze_parts = 0;
    size_t max_strings = 0;  /* 0 = auto-detect */

    /* Parse arguments */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--all-strings") == 0) {
            show_all_strings = 1;
        } else if (strcmp(argv[i], "-x") == 0 || strcmp(argv[i], "--hex") == 0) {
            show_hex = 1;
        } else if (strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--decode") == 0) {
            decode_tags = 1;
            /* Check if next arg is a number */
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                decode_limit = atoi(argv[i + 1]);
                if (decode_limit > 0) i++;
            }
        } else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--structure") == 0) {
            analyze_structure = 1;
        } else if (strcmp(argv[i], "--deep") == 0) {
            deep_parse = 1;
        } else if (strcmp(argv[i], "-f") == 0 || strcmp(argv[i], "--full") == 0) {
            full_analysis = 1;
        } else if (strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--map") == 0) {
            map_only = 1;
        } else if (strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--parts") == 0) {
            analyze_parts = 1;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-n") == 0 || strcmp(argv[i], "--num-strings") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: -n requires a number\n");
                return 1;
            }
            max_strings = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--tsv") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --tsv requires an output filename\n");
                return 1;
            }
            tsv_output = argv[++i];
        } else if (strcmp(argv[i], "--tsv-strings") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --tsv-strings requires an output filename\n");
                return 1;
            }
            tsv_strings_output = argv[++i];
        } else if (strcmp(argv[i], "--audit") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --audit requires a filename\n");
                return 1;
            }
            audit_logfile = argv[++i];
        } else if (argv[i][0] != '-') {
            filename = argv[i];
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!filename) {
        fprintf(stderr, "Error: No input file specified\n\n");
        print_usage(argv[0]);
        return 1;
    }

    /* Enable audit logging if requested */
    if (audit_logfile) {
        ncs_audit_enable();
    }

    /* Load NCS file */
    ncs_file_t *ncs = ncs_load(filename);
    if (!ncs) {
        return 1;
    }

    printf("Loaded: %s\n", filename);

    /* Parse header */
    if (ncs_parse_header(ncs) != 0) {
        fprintf(stderr, "Failed to parse header\n");
        ncs_free(ncs);
        return 1;
    }

    /* Parse all sections */
    ncs_parse_format_marker(ncs);
    ncs_parse_dependencies(ncs);

    /* Parse strings */
    if (ncs_parse_strings(ncs, max_strings) != 0) {
        fprintf(stderr, "Failed to parse strings\n");
        ncs_free(ncs);
        return 1;
    }

    ncs_parse_metadata(ncs);

    /* Parse binary section */
    if (ncs_parse_binary(ncs) != 0) {
        fprintf(stderr, "Failed to parse binary section\n");
        ncs_free(ncs);
        return 1;
    }

    /* TSV output (can combine with other modes) */
    if (tsv_output) {
        ncs_output_tsv(ncs, tsv_output);
    }
    if (tsv_strings_output) {
        ncs_output_tsv_strings(ncs, tsv_strings_output);
    }

    /* Output based on flags */
    if (tsv_output || tsv_strings_output) {
        /* TSV output mode - skip other output unless explicitly requested */
        if (!full_analysis && !deep_parse && !analyze_structure &&
            !decode_tags && !map_only && !analyze_parts) {
            ncs_free(ncs);
            return 0;
        }
    }

    if (full_analysis) {
        ncs_analyze_complete(ncs);
        if (show_all_strings) {
            printf("\n");
            ncs_print_strings(ncs, 1);
        }
        /* Also include parts analysis in full mode for inv files */
        if (strcmp(ncs->header.type_name, "inv") == 0) {
            ncs_analyze_parts(ncs);
            ncs_count_parts_by_manufacturer(ncs);
        }
    } else if (deep_parse) {
        ncs_print_header(ncs);
        ncs_deep_parse(ncs);
    } else if (analyze_structure) {
        ncs_print_header(ncs);
        ncs_analyze_tag_structures(ncs);
    } else if (decode_tags) {
        ncs_print_header(ncs);
        ncs_decode_tag_values(ncs, decode_limit);
    } else if (map_only) {
        ncs_print_section_map(ncs);
    } else if (analyze_parts) {
        ncs_print_header(ncs);
        ncs_analyze_parts(ncs);
        ncs_count_parts_by_manufacturer(ncs);
    } else {
        /* Default output */
        ncs_print_header(ncs);

        if (ncs->deps.count > 0) {
            ncs_print_dependencies(ncs);
        }

        ncs_print_strings(ncs, show_all_strings);

        if (show_hex && ncs->header.binary_offset > 0) {
            printf("\n=== Binary Section (first 256 bytes) ===\n");
            size_t bin_size = ncs->size - ncs->header.binary_offset;
            size_t dump_size = bin_size < 256 ? bin_size : 256;
            ncs_print_hex(ncs->data, ncs->header.binary_offset, dump_size);
        }
    }

    /* Write audit report if enabled */
    if (audit_logfile && ncs_audit_is_enabled()) {
        FILE *audit_fp = fopen(audit_logfile, "w");
        if (audit_fp) {
            /* Redirect stdout to audit file */
            FILE *saved_stdout = stdout;
            stdout = audit_fp;

            ncs_audit_report(ncs->size);

            /* Restore stdout */
            stdout = saved_stdout;
            fclose(audit_fp);

            printf("Audit log written to: %s\n", audit_logfile);
        } else {
            fprintf(stderr, "Warning: Failed to open audit log file: %s\n", audit_logfile);
        }
        ncs_audit_cleanup();
    }

    ncs_free(ncs);
    return 0;
}
