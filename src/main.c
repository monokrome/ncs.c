#include "ncs.h"
#include "ncs_compress.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void print_usage(const char *prog_name) {
    printf("Usage: %s [options] <ncs-file>\n", prog_name);
    printf("\nOptions:\n");
    printf("  -a, --all-strings      Show all strings (default: first/last 20)\n");
    printf("  -n, --num-strings N    Parse exactly N strings\n");
    printf("  -d, --decode           Decode binary section (experimental)\n");
#if NCS_AUDIT_AVAILABLE
    printf("  --audit <logfile>      Enable audit logging and write to file\n");
#endif
    printf("  -h, --help             Show this help message\n");
    printf("\nCompression Options:\n");
    printf("  --oodle-dll <path>     Load native Oodle library (.dll/.so)\n");
    printf("  --oodle-exec <cmd>     Use external command for decompression\n");
    printf("                         Command is invoked as: <cmd> <input> <output>\n");
    printf("\nExamples:\n");
    printf("  %s file.bin                    # Parse and show basic info\n", prog_name);
    printf("  %s -a file.bin                 # Show all strings\n", prog_name);
    printf("  %s -n 3341 file.bin            # Parse exactly 3341 strings\n", prog_name);
    printf("  %s -d file.bin                 # Decode binary section\n", prog_name);
#if NCS_AUDIT_AVAILABLE
    printf("  %s --audit report.log file.bin # Generate audit report\n", prog_name);
#endif
    printf("\n  # Using native Oodle library:\n");
    printf("  %s --oodle-dll oo2core_9_win64.dll file.ncs\n", prog_name);
    printf("\n  # Using Wine with ooz.exe:\n");
    printf("  %s --oodle-exec \"wine /path/to/ooz.exe -d\" file.ncs\n", prog_name);
}

int main(int argc, char *argv[]) {
    const char *filename = NULL;
    int show_all_strings = 0;
    int do_decode = 0;
    size_t max_strings = 0;  /* 0 = auto-detect */
    const char *oodle_dll_path = NULL;
    const char *oodle_exec_cmd = NULL;
#if NCS_AUDIT_AVAILABLE
    const char *audit_logfile = NULL;
#endif

    /* Parse arguments */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--all-strings") == 0) {
            show_all_strings = 1;
        } else if (strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--decode") == 0) {
            do_decode = 1;
        } else if (strcmp(argv[i], "-n") == 0 || strcmp(argv[i], "--num-strings") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Error: -n requires a number\n");
                return 1;
            }
            max_strings = (size_t)atoi(argv[i]);
        } else if (strcmp(argv[i], "--oodle-dll") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Error: --oodle-dll requires a path\n");
                return 1;
            }
            oodle_dll_path = argv[i];
        } else if (strcmp(argv[i], "--oodle-exec") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Error: --oodle-exec requires a command\n");
                return 1;
            }
            oodle_exec_cmd = argv[i];
#if NCS_AUDIT_AVAILABLE
        } else if (strcmp(argv[i], "--audit") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "Error: --audit requires a filename\n");
                return 1;
            }
            audit_logfile = argv[i];
#endif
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
#if NCS_AUDIT_AVAILABLE
    if (audit_logfile) {
        ncs_audit_enable();
    }
#endif

    /* Initialize compression subsystem */
    ncs_compress_init();

    /* Configure compression providers from CLI options */
    if (oodle_dll_path) {
        ncs_compress_error_t err = ncs_compress_set_oodle_library(oodle_dll_path);
        if (err != NCS_COMPRESS_OK) {
            fprintf(stderr, "Warning: Failed to load Oodle library: %s\n",
                    ncs_compress_error_string(err));
        }
    }
    if (oodle_exec_cmd) {
        ncs_compress_error_t err = ncs_compress_set_oodle_exec(oodle_exec_cmd);
        if (err != NCS_COMPRESS_OK) {
            fprintf(stderr, "Warning: Failed to configure Oodle exec: %s\n",
                    ncs_compress_error_string(err));
        }
    }

    /* Load and parse file */
    ncs_file_t *ncs = ncs_load(filename);
    if (!ncs) {
        fprintf(stderr, "Error: Failed to load file: %s\n", filename);
        ncs_compress_cleanup();
#if NCS_AUDIT_AVAILABLE
        ncs_audit_cleanup();
#endif
        return 1;
    }

    if (ncs_parse_header(ncs) != 0) {
        fprintf(stderr, "Error: Failed to parse header\n");
        ncs_free(ncs);
        ncs_compress_cleanup();
#if NCS_AUDIT_AVAILABLE
        ncs_audit_cleanup();
#endif
        return 1;
    }

    ncs_parse_format_marker(ncs);
    ncs_parse_dependencies(ncs);

    if (ncs_parse_strings(ncs, max_strings) != 0) {
        fprintf(stderr, "Error: Failed to parse strings\n");
        ncs_free(ncs);
        ncs_compress_cleanup();
#if NCS_AUDIT_AVAILABLE
        ncs_audit_cleanup();
#endif
        return 1;
    }

    ncs_parse_metadata(ncs);

    if (ncs_parse_binary(ncs) != 0) {
        fprintf(stderr, "Error: Failed to parse binary section\n");
        ncs_free(ncs);
        ncs_compress_cleanup();
#if NCS_AUDIT_AVAILABLE
        ncs_audit_cleanup();
#endif
        return 1;
    }

    /* Print basic information */
    ncs_print_header(ncs);

    /* Print strings */
    ncs_print_strings(ncs, show_all_strings);

    /* Decode binary section if requested */
    if (do_decode) {
        printf("\n=== Decoding Binary Section ===\n");
        ncs_data_t data;
        if (ncs_decode_data(ncs, &data) == 0) {
            printf("Decoded %zu records with %zu types\n",
                   data.count, data.types.count);
            ncs_free_data(&data);
        } else {
            printf("Decode failed (format may not be fully supported yet)\n");
        }
    }

    /* Print audit report if enabled */
#if NCS_AUDIT_AVAILABLE
    if (audit_logfile) {
        printf("\n");
        ncs_audit_report(ncs->size);
    }
    ncs_audit_cleanup();
#endif

    ncs_free(ncs);
    ncs_compress_cleanup();
    return 0;
}
