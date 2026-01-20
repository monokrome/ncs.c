#include "test_framework.h"
#include "ncs_compress.h"
#include <stdlib.h>

TEST(compress_init_cleanup) {
    ncs_compress_error_t err = ncs_compress_init();
    ASSERT_EQ(err, NCS_COMPRESS_OK);

    /* Double init should be OK */
    err = ncs_compress_init();
    ASSERT_EQ(err, NCS_COMPRESS_OK);

    ncs_compress_cleanup();
}

TEST(compress_available_no_provider) {
    /* After cleanup, no provider should be available */
    ncs_compress_cleanup();
    ASSERT_EQ(ncs_compress_available(), 0);

    /* Re-init for other tests */
    ncs_compress_init();
}

TEST(decompress_null_src) {
    uint8_t dst[64];
    size_t out_size;

    ncs_compress_error_t err = ncs_decompress(NULL, 0, dst, sizeof(dst), &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_INPUT);
}

TEST(decompress_zero_src_size) {
    uint8_t src[] = {0x00};
    uint8_t dst[64];
    size_t out_size;

    ncs_compress_error_t err = ncs_decompress(src, 0, dst, sizeof(dst), &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_INPUT);
}

TEST(decompress_null_dst) {
    uint8_t src[] = {0x8C, 0x00, 0x00, 0x00};
    size_t out_size;

    ncs_compress_error_t err = ncs_decompress(src, sizeof(src), NULL, 0, &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_OUTPUT);
}

TEST(decompress_zero_dst_size) {
    uint8_t src[] = {0x8C, 0x00, 0x00, 0x00};
    uint8_t dst[1];
    size_t out_size;

    ncs_compress_error_t err = ncs_decompress(src, sizeof(src), dst, 0, &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_OUTPUT);
}

TEST(decompress_no_provider) {
    uint8_t src[] = {0x8C, 0x00, 0x00, 0x00};
    uint8_t dst[64];
    size_t out_size;

    /* Ensure no provider */
    ncs_compress_cleanup();

    ncs_compress_error_t err = ncs_decompress(src, sizeof(src), dst, sizeof(dst), &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_NO_PROVIDER);

    /* Re-init */
    ncs_compress_init();
}

TEST(decompress_alloc_null_src) {
    uint8_t *out_data;
    size_t out_size;

    ncs_compress_error_t err = ncs_decompress_alloc(NULL, 0, 64, &out_data, &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_INPUT);
}

TEST(decompress_alloc_zero_src_size) {
    uint8_t src[] = {0x00};
    uint8_t *out_data;
    size_t out_size;

    ncs_compress_error_t err = ncs_decompress_alloc(src, 0, 64, &out_data, &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_INPUT);
}

TEST(decompress_alloc_null_out_data) {
    uint8_t src[] = {0x8C, 0x00, 0x00, 0x00};
    size_t out_size;

    ncs_compress_error_t err = ncs_decompress_alloc(src, sizeof(src), 64, NULL, &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_OUTPUT);
}

TEST(decompress_alloc_no_provider) {
    uint8_t src[] = {0x8C, 0x00, 0x00, 0x00};
    uint8_t *out_data;
    size_t out_size;

    ncs_compress_cleanup();

    ncs_compress_error_t err = ncs_decompress_alloc(src, sizeof(src), 64, &out_data, &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_NO_PROVIDER);

    ncs_compress_init();
}

TEST(set_oodle_library_null) {
    ncs_compress_error_t err = ncs_compress_set_oodle_library(NULL);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_INPUT);
}

TEST(set_oodle_exec_null) {
    ncs_compress_error_t err = ncs_compress_set_oodle_exec(NULL);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_INPUT);
}

TEST(register_null_provider) {
    ncs_compress_error_t err = ncs_compress_register(NULL);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_INVALID_INPUT);
}

TEST(detect_no_provider) {
    uint8_t data[] = {0x8C, 0x00};

    ncs_compress_cleanup();

    ncs_compress_algorithm_t algo = ncs_compress_detect(data, sizeof(data));
    ASSERT_EQ(algo, NCS_COMPRESS_UNKNOWN);

    ncs_compress_init();
}

TEST_SUITE(compress) {
    printf("\nCompression API Tests:\n");
    RUN_TEST(compress_init_cleanup);
    RUN_TEST(compress_available_no_provider);
    RUN_TEST(decompress_null_src);
    RUN_TEST(decompress_zero_src_size);
    RUN_TEST(decompress_null_dst);
    RUN_TEST(decompress_zero_dst_size);
    RUN_TEST(decompress_no_provider);
    RUN_TEST(decompress_alloc_null_src);
    RUN_TEST(decompress_alloc_zero_src_size);
    RUN_TEST(decompress_alloc_null_out_data);
    RUN_TEST(decompress_alloc_no_provider);
    RUN_TEST(set_oodle_library_null);
    RUN_TEST(set_oodle_exec_null);
    RUN_TEST(register_null_provider);
    RUN_TEST(detect_no_provider);
}
