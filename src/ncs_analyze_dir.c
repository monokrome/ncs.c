#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    const char *dir_path = NULL;

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <directory>\n", argv[0]);
        fprintf(stderr, "Example: %s \"/home/polar/Documents/Borderlands 4/ncsdata/pakchunk0-Windows_0_P\"\n", argv[0]);
        return 1;
    }

    dir_path = argv[1];

    printf("NCS Cross-File Analysis Tool\n");
    printf("Analyzing directory: %s\n", dir_path);
    printf("===========================================\n\n");

    ncs_cross_file_analysis(dir_path);

    return 0;
}
