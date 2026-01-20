#include "test_framework.h"
#include "ncs_compress.h"

TEST(algorithm_name_none) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_NONE), "none");
}

TEST(algorithm_name_kraken) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_OODLE_KRAKEN), "oodle-kraken");
}

TEST(algorithm_name_mermaid) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_OODLE_MERMAID), "oodle-mermaid");
}

TEST(algorithm_name_selkie) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_OODLE_SELKIE), "oodle-selkie");
}

TEST(algorithm_name_leviathan) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_OODLE_LEVIATHAN), "oodle-leviathan");
}

TEST(algorithm_name_hydra) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_OODLE_HYDRA), "oodle-hydra");
}

TEST(algorithm_name_lzna) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_LZNA), "lzna");
}

TEST(algorithm_name_bitknit) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_BITKNIT), "bitknit");
}

TEST(algorithm_name_unknown) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name(NCS_COMPRESS_UNKNOWN), "unknown");
}

TEST(algorithm_name_invalid) {
    ASSERT_STR_EQ(ncs_compress_algorithm_name((ncs_compress_algorithm_t)100), "unknown");
}

TEST(error_string_ok) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_OK), "success");
}

TEST(error_string_invalid_input) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_INVALID_INPUT), "invalid input");
}

TEST(error_string_invalid_output) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_INVALID_OUTPUT), "invalid output");
}

TEST(error_string_buffer_too_small) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_BUFFER_TOO_SMALL), "buffer too small");
}

TEST(error_string_corrupt_data) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_CORRUPT_DATA), "corrupt data");
}

TEST(error_string_unsupported) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_UNSUPPORTED), "unsupported algorithm");
}

TEST(error_string_no_provider) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_NO_PROVIDER), "no provider registered");
}

TEST(error_string_internal) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_INTERNAL), "internal error");
}

TEST(error_string_library_load) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_LIBRARY_LOAD), "failed to load library");
}

TEST(error_string_exec_failed) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_EXEC_FAILED), "external command failed");
}

TEST(error_string_size_mismatch) {
    ASSERT_STR_EQ(ncs_compress_error_string(NCS_COMPRESS_ERROR_SIZE_MISMATCH), "decompressed size mismatch");
}

TEST(error_string_unknown) {
    ASSERT_STR_EQ(ncs_compress_error_string((ncs_compress_error_t)-100), "unknown error");
}

TEST(provider_name_none) {
    ncs_compress_cleanup();
    ASSERT_STR_EQ(ncs_compress_provider_name(), "none");
    ncs_compress_init();
}

TEST_SUITE(strings) {
    printf("\nAlgorithm/Error String Tests:\n");
    RUN_TEST(algorithm_name_none);
    RUN_TEST(algorithm_name_kraken);
    RUN_TEST(algorithm_name_mermaid);
    RUN_TEST(algorithm_name_selkie);
    RUN_TEST(algorithm_name_leviathan);
    RUN_TEST(algorithm_name_hydra);
    RUN_TEST(algorithm_name_lzna);
    RUN_TEST(algorithm_name_bitknit);
    RUN_TEST(algorithm_name_unknown);
    RUN_TEST(algorithm_name_invalid);
    RUN_TEST(error_string_ok);
    RUN_TEST(error_string_invalid_input);
    RUN_TEST(error_string_invalid_output);
    RUN_TEST(error_string_buffer_too_small);
    RUN_TEST(error_string_corrupt_data);
    RUN_TEST(error_string_unsupported);
    RUN_TEST(error_string_no_provider);
    RUN_TEST(error_string_internal);
    RUN_TEST(error_string_library_load);
    RUN_TEST(error_string_exec_failed);
    RUN_TEST(error_string_size_mismatch);
    RUN_TEST(error_string_unknown);
    RUN_TEST(provider_name_none);
}
