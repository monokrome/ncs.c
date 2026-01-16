/* Check what string is at a specific index */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <ncs-file> <string-index>\n", argv[0]);
        return 1;
    }

    ncs_file_t *ncs = ncs_load(argv[1]);
    if (!ncs) return 1;

    if (ncs_parse_header(ncs) != 0 || ncs_parse_strings(ncs, 0) != 0) {
        fprintf(stderr, "Failed to parse NCS file\n");
        ncs_free(ncs);
        return 1;
    }

    size_t idx = atoi(argv[2]);

    printf("String table has %zu entries\n", ncs->strings.count);
    printf("Requested index: %zu\n\n", idx);

    if (idx < ncs->strings.count) {
        const char *str = ncs->strings.strings[idx];
        if (str) {
            printf("string[%zu] = '%s'\n", idx, str);
            printf("Length: %zu\n", strlen(str));
            printf("Offset: 0x%zx\n", ncs->strings.offsets[idx]);
        } else {
            printf("string[%zu] = NULL\n", idx);
        }
    } else {
        printf("Index %zu is out of bounds (max: %zu)\n", idx, ncs->strings.count - 1);
    }

    ncs_free(ncs);
    return 0;
}
