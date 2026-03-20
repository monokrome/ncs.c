# NCS Library Examples

## Example 1: Basic File Parsing

```c
#include <ncs.h>
#include <ncs_compress.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin>\n", argv[0]);
        return 1;
    }

    ncs_compress_init();

    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) {
        fprintf(stderr, "Error: Failed to load %s\n", argv[1]);
        return 1;
    }

    if (ncs_parse_header(ncs) != 0) {
        fprintf(stderr, "Error: Failed to parse header\n");
        ncs_free(ncs);
        return 1;
    }

    ncs_parse_strings(ncs, 0);

    printf("Type: %s\n", ncs->header.type_name);
    printf("Format: %s\n", ncs->header.format_code);
    printf("Strings: %zu\n", ncs->strings.count);

    ncs_free(ncs);
    ncs_compress_cleanup();
    return 0;
}
```

## Example 2: String Table Search

```c
#include <ncs.h>
#include <ncs_compress.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.bin> [search]\n", argv[0]);
        return 1;
    }

    ncs_compress_init();

    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) return 1;
    ncs_parse_header(ncs);
    ncs_parse_strings(ncs, 0);

    const char *search = (argc > 2) ? argv[2] : NULL;
    size_t found = 0;

    for (size_t i = 0; i < ncs->strings.count; i++) {
        const char *str = ncs->strings.strings[i];
        if (!search || strstr(str, search)) {
            printf("[%5zu] %s\n", i, str);
            found++;
        }
    }

    printf("\n%zu strings %s\n", found, search ? "matched" : "total");

    ncs_free(ncs);
    ncs_compress_cleanup();
    return 0;
}
```

## Example 3: Full Decode

```c
#include <ncs.h>
#include <ncs_compress.h>
#include <stdio.h>

static void print_node(const ncs_node_t *node, int depth);

static void print_indent(int depth) {
    for (int i = 0; i < depth; i++) printf("  ");
}

static void print_node(const ncs_node_t *node, int depth) {
    if (!node) return;

    switch (node->kind) {
        case NCS_KIND_VALUE:
            if (node->value_flags & NCS_VFLAG_ASSET) {
                printf("%s'%s'", node->value.asset.type_name, node->value.asset.path);
            } else {
                printf("\"%s\"", node->value.string ? node->value.string : "");
            }
            break;

        case NCS_KIND_ARRAY:
            printf("[\n");
            for (size_t i = 0; i < node->value.array.count; i++) {
                print_indent(depth + 1);
                print_node(&node->value.array.elements[i], depth + 1);
                printf("\n");
            }
            print_indent(depth);
            printf("]");
            break;

        case NCS_KIND_STRUCT:
            printf("{\n");
            for (size_t i = 0; i < node->value.object.count; i++) {
                ncs_entry_t *e = &node->value.object.entries[i];
                print_indent(depth + 1);
                printf("%s: ", e->key);
                print_node(e->node, depth + 1);
                printf("\n");
            }
            print_indent(depth);
            printf("}");
            break;

        default:
            printf("null");
            break;
    }
}

int main(int argc, char **argv) {
    if (argc < 2) return 1;

    ncs_compress_init();

    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) return 1;
    ncs_parse_header(ncs);
    ncs_parse_strings(ncs, 0);

    ncs_data_t data;
    if (ncs_decode_data(ncs, &data) == 0) {
        printf("Types: %zu, Records: %zu\n\n", data.types.count, data.count);

        for (size_t r = 0; r < data.count; r++) {
            printf("--- Record %zu ---\n", r);
            ncs_record_t *rec = &data.records[r];
            for (size_t e = 0; e < rec->count; e++) {
                printf("%s: ", rec->entries[e].key);
                print_node(rec->entries[e].node, 0);
                printf("\n");
            }
        }

        ncs_free_data(&data);
    }

    ncs_free(ncs);
    ncs_compress_cleanup();
    return 0;
}
```

## Example 4: Streaming Parse

Process data through the streaming interface:

```c
#include <ncs.h>
#include <ncs_stream.h>
#include <ncs_compress.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) return 1;

    ncs_compress_init();

    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) return 1;
    ncs_parse_header(ncs);

    size_t payload_off = ncs->header.payload_offset;
    size_t payload_len = ncs->size - payload_off;

    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, ncs->data + payload_off, payload_len);
    ncs_reader_t reader = ncs_reader_from_mem(&mr);

    ncs_stream_result_t result;
    if (ncs_stream_parse(&reader, &result) == 0) {
        printf("Type: %s\n", result.type_name);
        printf("Format: %s\n", result.format_code);
        printf("Strings: %zu\n", result.strings.count);
        printf("Types: %zu\n", result.data.types.count);
        printf("Records: %zu\n", result.data.count);
        ncs_stream_result_free(&result);
    }

    ncs_free(ncs);
    ncs_compress_cleanup();
    return 0;
}
```

## Building Examples

```bash
# Against installed library
gcc example.c -lncs -o example

# Against local build
gcc -Iinclude example.c -Lbuild -lncs -o example
```

## Further Reading

- [API.md](API.md) - Complete API reference
- [BUILD.md](BUILD.md) - Build instructions
