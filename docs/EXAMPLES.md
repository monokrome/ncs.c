# NCS Library Examples

## Example 1: Basic File Parsing

Parse an NCS file and display basic information:

```c
#include <ncs.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin>\n", argv[0]);
        return 1;
    }

    // Load the NCS file
    ncs_file_t *ncs = ncs_load_file(argv[1]);
    if (!ncs) {
        fprintf(stderr, "Error: Failed to load %s\n", argv[1]);
        return 1;
    }

    // Display basic information
    printf("=== NCS File Information ===\n");
    printf("File: %s\n", argv[1]);
    printf("Size: %zu bytes\n", ncs->size);
    printf("Type: %s\n", ncs->header.type_name);
    printf("Format Code: %s\n", ncs->header.format_code);
    printf("String Count: %zu\n", ncs->string_table.count);

    if (ncs->deps.count > 0) {
        printf("Dependencies: %zu\n", ncs->deps.count);
        for (size_t i = 0; i < ncs->deps.count; i++) {
            printf("  [%zu] %s\n", i, ncs->deps.deps[i]);
        }
    }

    // Cleanup
    ncs_free(ncs);
    return 0;
}
```

**Build:**
```bash
gcc example1.c -lncs -o example1
./example1 Nexus-Data-inv0.bin
```

## Example 2: String Table Iteration

Iterate over all strings in the string table:

```c
#include <ncs.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin> [search]\n", argv[0]);
        return 1;
    }

    ncs_file_t *ncs = ncs_load_file(argv[1]);
    if (!ncs) {
        fprintf(stderr, "Error: Failed to load file\n");
        return 1;
    }

    const char *search = (argc > 2) ? argv[2] : NULL;
    size_t found = 0;

    // Iterate over all strings
    for (size_t i = 0; i < ncs->string_table.count; i++) {
        const char *str = ncs->string_table.strings[i];

        // If search term provided, filter results
        if (search == NULL || strstr(str, search) != NULL) {
            printf("[%5zu] %s\n", i, str);
            found++;
        }
    }

    if (search) {
        printf("\nFound %zu strings matching '%s'\n", found, search);
    } else {
        printf("\nTotal strings: %zu\n", found);
    }

    ncs_free(ncs);
    return 0;
}
```

**Usage:**
```bash
# List all strings
./example2 Nexus-Data-inv0.bin

# Search for specific strings
./example2 Nexus-Data-inv0.bin "ammo"
./example2 Nexus-Data-inv0.bin "firmware"
```

## Example 3: Bit-Packed Section Reader

Read and decode the bit-packed section:

```c
#include <ncs.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin>\n", argv[0]);
        return 1;
    }

    ncs_file_t *ncs = ncs_load_file(argv[1]);
    if (!ncs) {
        fprintf(stderr, "Error: Failed to load file\n");
        return 1;
    }

    // Calculate bits needed for string indices
    int bits_needed = 0;
    size_t count = ncs->string_table.count;
    while (count > 0) {
        bits_needed++;
        count >>= 1;
    }

    printf("String table: %zu strings\n", ncs->string_table.count);
    printf("Bits needed: %d\n", bits_needed);
    printf("\n=== Bit-Packed Section ===\n");

    // Initialize bit reader at binary section start
    ncs_bit_reader_t reader;
    const size_t bit_packed_size = 161;  // Known size for inv0.bin
    ncs_bit_reader_init(&reader,
                        ncs->data + ncs->header.binary_offset,
                        bit_packed_size);

    // Read indices
    size_t idx_count = 0;
    while (ncs_bit_reader_has_bits(&reader, bits_needed)) {
        uint32_t index = ncs_bit_reader_read(&reader, bits_needed);

        // Validate index
        if (index >= ncs->string_table.count) {
            printf("[%3zu] INVALID: %u (max %zu)\n",
                   idx_count, index, ncs->string_table.count - 1);
            break;
        }

        // Print string
        printf("[%3zu] idx=%4u: %s\n",
               idx_count, index, ncs->string_table.strings[index]);
        idx_count++;

        // Limit output
        if (idx_count >= 20) {
            printf("... (%zu more indices)\n",
                   (bit_packed_size * 8) / bits_needed - idx_count);
            break;
        }
    }

    printf("\nDecoded %zu indices from %zu bytes\n",
           idx_count, bit_packed_size);

    ncs_free(ncs);
    return 0;
}
```

## Example 4: Parse Coverage Audit

Generate a detailed parse coverage report:

```c
#include <ncs.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin>\n", argv[0]);
        return 1;
    }

    ncs_file_t *ncs = ncs_load_file(argv[1]);
    if (!ncs) {
        fprintf(stderr, "Error: Failed to load file\n");
        return 1;
    }

    // Record parsing regions with confidence levels
    // (This is normally done during parsing, shown here for example)

    // Header
    ncs_audit_record_parse(0, 16, NCS_CONFIDENCE_MEDIUM,
                           "header (2x uint64)");

    // Type name
    size_t type_len = strlen(ncs->header.type_name) + 1;
    ncs_audit_record_parse(ncs->header.type_offset, type_len,
                           NCS_CONFIDENCE_HIGH, "type_name");

    // Format code
    size_t fmt_len = strlen(ncs->header.format_code) + 1;
    ncs_audit_record_parse(ncs->header.format_offset, fmt_len,
                           NCS_CONFIDENCE_HIGH, "format_code");

    // String table
    ncs_audit_record_parse(ncs->string_table.offset,
                           ncs->string_table.size,
                           NCS_CONFIDENCE_HIGH,
                           "string_table");

    // Binary section
    size_t binary_size = ncs->size - ncs->header.binary_offset;
    ncs_audit_record_parse(ncs->header.binary_offset,
                           binary_size,
                           NCS_CONFIDENCE_HIGH,
                           "binary_section");

    // Print comprehensive audit report
    printf("=== Parse Coverage Audit ===\n\n");
    ncs_audit_print_report(argv[1], ncs->size);

    ncs_free(ncs);
    return 0;
}
```

## Example 5: Batch Processing

Process multiple NCS files in a directory:

```c
#include <ncs.h>
#include <stdio.h>
#include <dirent.h>
#include <string.h>

void process_file(const char *filepath) {
    ncs_file_t *ncs = ncs_load_file(filepath);
    if (!ncs) {
        fprintf(stderr, "Failed to load: %s\n", filepath);
        return;
    }

    printf("%-50s | %-10s | %-10s | %6zu strings\n",
           filepath,
           ncs->header.type_name,
           ncs->header.format_code,
           ncs->string_table.count);

    ncs_free(ncs);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <directory>\n", argv[0]);
        return 1;
    }

    DIR *dir = opendir(argv[1]);
    if (!dir) {
        perror("opendir");
        return 1;
    }

    printf("Processing NCS files in: %s\n\n", argv[1]);
    printf("%-50s | %-10s | %-10s | %s\n",
           "File", "Type", "Format", "Strings");
    printf("%s\n", "-----------------------------------------------------------"
                   "-----------------------------------");

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        // Skip non-.bin files
        size_t len = strlen(entry->d_name);
        if (len < 4 || strcmp(entry->d_name + len - 4, ".bin") != 0) {
            continue;
        }

        // Build full path
        char filepath[1024];
        snprintf(filepath, sizeof(filepath), "%s/%s",
                 argv[1], entry->d_name);

        process_file(filepath);
    }

    closedir(dir);
    return 0;
}
```

**Build:**
```bash
gcc example5.c -lncs -o batch_process
./batch_process /path/to/ncs/files/
```

## Example 6: Error Handling

Proper error handling pattern:

```c
#include <ncs.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin>\n", argv[0]);
        return 1;
    }

    // Attempt to load file
    ncs_file_t *ncs = ncs_load_file(argv[1]);
    if (!ncs) {
        // Print system error if available
        if (errno != 0) {
            fprintf(stderr, "Error loading %s: %s\n",
                    argv[1], strerror(errno));
        } else {
            fprintf(stderr, "Error: Failed to load %s (invalid format?)\n",
                    argv[1]);
        }
        return 1;
    }

    // Validate critical fields
    if (!ncs->header.type_name) {
        fprintf(stderr, "Error: Missing type name\n");
        ncs_free(ncs);
        return 1;
    }

    if (!ncs->header.format_code) {
        fprintf(stderr, "Error: Missing format code\n");
        ncs_free(ncs);
        return 1;
    }

    if (ncs->string_table.count == 0) {
        fprintf(stderr, "Warning: No strings found\n");
    }

    // Process file
    printf("Successfully loaded: %s\n", argv[1]);
    printf("Type: %s\n", ncs->header.type_name);
    printf("Format: %s\n", ncs->header.format_code);

    // Always cleanup
    ncs_free(ncs);
    return 0;
}
```

## Compiling Examples

### Static Linking (Standalone)

```bash
gcc example.c -static -lncs -o example
```

### Dynamic Linking

```bash
gcc example.c -lncs -o example

# May need to set library path
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH
./example file.bin
```

### With CMake

Create `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.10)
project(ncs_examples C)

find_library(NCS_LIB ncs)
include_directories(/usr/local/include)

add_executable(example1 example1.c)
target_link_libraries(example1 ${NCS_LIB})

add_executable(example2 example2.c)
target_link_libraries(example2 ${NCS_LIB})
```

Then build:

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## Further Reading

- [API.md](API.md) - Complete API reference
- [BUILD.md](BUILD.md) - Build instructions
- [BINARY_SECTION_FINDINGS.md](BINARY_SECTION_FINDINGS.md) - Format details
