#include "test_framework.h"
#include "ncs_compress.h"

/* Include test suites */
#include "test_bit_reader.c"
#include "test_compress.c"
#include "test_strings.c"
#include "test_stream.c"

int main(void) {
    printf("NCS Library Test Suite\n");
    printf("======================\n\n");

    /* Initialize compression subsystem */
    ncs_compress_init();

    /* Run all test suites */
    run_bit_reader_tests();
    run_compress_tests();
    run_strings_tests();
    run_stream_tests();

    /* Cleanup */
    ncs_compress_cleanup();

    PRINT_RESULTS();
    return TEST_EXIT_CODE();
}
