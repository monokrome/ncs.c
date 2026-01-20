#include "test_framework.h"
#include "ncs_compress.h"

/* Include mock test suite */
#include "test_mocks.c"

int main(void) {
    printf("NCS Library Mock Test Suite\n");
    printf("============================\n\n");

    /* Run mock test suite */
    run_mocks_tests();

    PRINT_RESULTS();
    return TEST_EXIT_CODE();
}
