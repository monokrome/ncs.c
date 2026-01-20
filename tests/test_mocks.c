#include "test_framework.h"
#include "ncs_compress.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/*
 * Mock state - controls what the mocked functions return
 */
static int g_mock_dlopen_fail = 0;
static int g_mock_dlsym_fail = 0;
static int g_mock_decompress_result = 100;  /* Positive = success, bytes decompressed */
static int g_mock_system_result = 0;
static char g_mock_system_command[1024] = {0};
static const uint8_t *g_mock_output_data = NULL;
static size_t g_mock_output_size = 0;

/* Track if cleanup was called */
static int g_mock_dlclose_called = 0;


/*
 * Mock dlopen/dlsym/dlclose for native Oodle provider tests
 */
void *__wrap_dlopen(const char *filename, int flags) {
    (void)filename;
    (void)flags;
    if (g_mock_dlopen_fail) {
        return NULL;
    }
    return (void *)0xDEADBEEF;  /* Fake handle */
}

void *__wrap_dlsym(void *handle, const char *symbol) {
    (void)handle;
    if (g_mock_dlsym_fail) {
        return NULL;
    }
    /* Return mock function for OodleLZ_Decompress */
    if (strcmp(symbol, "OodleLZ_Decompress") == 0) {
        extern int mock_oodle_decompress(const void *, size_t, void *, size_t,
                                          int, int, int, void *, size_t,
                                          void *, void *, void *, size_t, int);
        return (void *)mock_oodle_decompress;
    }
    /* OodleLZ_Compress is optional, return NULL */
    return NULL;
}

int __wrap_dlclose(void *handle) {
    (void)handle;
    g_mock_dlclose_called = 1;
    return 0;
}

char *__wrap_dlerror(void) {
    return "mock error";
}

/* Mock OodleLZ_Decompress implementation */
int mock_oodle_decompress(const void *compBuf, size_t compBufSize,
                          void *rawBuf, size_t rawLen,
                          int fuzzSafe, int checkCRC, int verbosity,
                          void *decBufBase, size_t decBufSize,
                          void *fpCallback, void *callbackUserData,
                          void *decoderMemory, size_t decoderMemorySize,
                          int threadPhase) {
    (void)compBuf; (void)compBufSize; (void)fuzzSafe; (void)checkCRC;
    (void)verbosity; (void)decBufBase; (void)decBufSize; (void)fpCallback;
    (void)callbackUserData; (void)decoderMemory; (void)decoderMemorySize;
    (void)threadPhase;

    if (g_mock_decompress_result <= 0) {
        return g_mock_decompress_result;
    }

    /* Copy mock output data if provided */
    if (g_mock_output_data && g_mock_output_size > 0) {
        size_t copy_size = g_mock_output_size < rawLen ? g_mock_output_size : rawLen;
        memcpy(rawBuf, g_mock_output_data, copy_size);
    }

    return g_mock_decompress_result;
}

/*
 * Mock system() for exec provider tests
 */
int __wrap_system(const char *command) {
    if (command) {
        strncpy(g_mock_system_command, command, sizeof(g_mock_system_command) - 1);
        g_mock_system_command[sizeof(g_mock_system_command) - 1] = '\0';
    }
    return g_mock_system_result;
}

/*
 * Helper to reset all mock state
 */
static void reset_mocks(void) {
    g_mock_dlopen_fail = 0;
    g_mock_dlsym_fail = 0;
    g_mock_decompress_result = 100;
    g_mock_system_result = 0;
    g_mock_system_command[0] = '\0';
    g_mock_output_data = NULL;
    g_mock_output_size = 0;
    g_mock_dlclose_called = 0;
    ncs_compress_cleanup();
}

/*
 * Native Oodle Provider Tests
 */

TEST(native_provider_init_success) {
    reset_mocks();

    /* Set library path first */
    ncs_compress_error_t err = ncs_compress_set_oodle_library("/fake/oodle.so");
    ASSERT_EQ(err, NCS_COMPRESS_OK);

    /* Provider should be registered and working */
    ASSERT(ncs_compress_available());
    ASSERT_STR_EQ(ncs_compress_provider_name(), "oodle-native");
}

TEST(native_provider_init_dlopen_fail) {
    reset_mocks();
    g_mock_dlopen_fail = 1;

    ncs_compress_error_t err = ncs_compress_set_oodle_library("/fake/oodle.so");
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_LIBRARY_LOAD);
}

TEST(native_provider_init_dlsym_fail) {
    reset_mocks();
    g_mock_dlsym_fail = 1;

    ncs_compress_error_t err = ncs_compress_set_oodle_library("/fake/oodle.so");
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_LIBRARY_LOAD);

    /* Should have closed the library */
    ASSERT(g_mock_dlclose_called);
}

TEST(native_provider_detect_kraken) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    uint8_t data[] = {0x8C, 0x00};  /* Kraken header */
    ncs_compress_algorithm_t algo = ncs_compress_detect(data, sizeof(data));
    ASSERT_EQ(algo, NCS_COMPRESS_OODLE_KRAKEN);
}

TEST(native_provider_detect_mermaid) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    uint8_t data[] = {0xCC, 0x00};  /* Mermaid header */
    ncs_compress_algorithm_t algo = ncs_compress_detect(data, sizeof(data));
    ASSERT_EQ(algo, NCS_COMPRESS_OODLE_MERMAID);
}

TEST(native_provider_detect_selkie) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    uint8_t data[] = {0xAC, 0x00};  /* Selkie header */
    ncs_compress_algorithm_t algo = ncs_compress_detect(data, sizeof(data));
    ASSERT_EQ(algo, NCS_COMPRESS_OODLE_SELKIE);
}

TEST(native_provider_detect_leviathan) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    uint8_t data[] = {0xEC, 0x00};  /* Leviathan header */
    ncs_compress_algorithm_t algo = ncs_compress_detect(data, sizeof(data));
    ASSERT_EQ(algo, NCS_COMPRESS_OODLE_LEVIATHAN);
}

TEST(native_provider_detect_null_data) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    ncs_compress_algorithm_t algo = ncs_compress_detect(NULL, 0);
    ASSERT_EQ(algo, NCS_COMPRESS_UNKNOWN);
}

TEST(native_provider_detect_small_data) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    uint8_t data[] = {0x8C};  /* Only 1 byte */
    ncs_compress_algorithm_t algo = ncs_compress_detect(data, 1);
    ASSERT_EQ(algo, NCS_COMPRESS_UNKNOWN);
}

TEST(native_provider_decompress_success) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    uint8_t src[] = {0x8C, 0x01, 0x02, 0x03};
    uint8_t dst[256];
    size_t out_size = 0;

    uint8_t expected[] = "decompressed data";
    g_mock_output_data = expected;
    g_mock_output_size = sizeof(expected);
    g_mock_decompress_result = sizeof(expected);

    ncs_compress_error_t err = ncs_decompress(src, sizeof(src), dst, sizeof(dst), &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_OK);
    ASSERT_EQ(out_size, sizeof(expected));
}

TEST(native_provider_decompress_fail) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    uint8_t src[] = {0x8C, 0x01, 0x02, 0x03};
    uint8_t dst[256];
    size_t out_size = 0;

    g_mock_decompress_result = -1;  /* Simulate failure */

    ncs_compress_error_t err = ncs_decompress(src, sizeof(src), dst, sizeof(dst), &out_size);
    ASSERT_EQ(err, NCS_COMPRESS_ERROR_CORRUPT_DATA);
}

TEST(native_provider_cleanup) {
    reset_mocks();
    ncs_compress_set_oodle_library("/fake/oodle.so");

    g_mock_dlclose_called = 0;
    ncs_compress_cleanup();

    ASSERT(g_mock_dlclose_called);
    ASSERT(!ncs_compress_available());
}

/*
 * Exec Provider Tests
 */

TEST(exec_provider_init_success) {
    reset_mocks();

    ncs_compress_error_t err = ncs_compress_set_oodle_exec("wine /path/to/ooz.exe -d");
    ASSERT_EQ(err, NCS_COMPRESS_OK);
    ASSERT_STR_EQ(ncs_compress_provider_name(), "oodle-exec");
}

TEST(exec_provider_command_stored) {
    reset_mocks();

    ncs_compress_set_oodle_exec("my-decompressor --decompress");
    ASSERT_STR_EQ(ncs_compress_get_oodle_exec_command(), "my-decompressor --decompress");
}

TEST(exec_provider_detect_kraken) {
    reset_mocks();
    ncs_compress_set_oodle_exec("ooz -d");

    uint8_t data[] = {0x8C, 0x00};
    ncs_compress_algorithm_t algo = ncs_compress_detect(data, sizeof(data));
    ASSERT_EQ(algo, NCS_COMPRESS_OODLE_KRAKEN);
}

TEST(exec_provider_detect_null) {
    reset_mocks();
    ncs_compress_set_oodle_exec("ooz -d");

    ncs_compress_algorithm_t algo = ncs_compress_detect(NULL, 0);
    ASSERT_EQ(algo, NCS_COMPRESS_UNKNOWN);
}

/*
 * Note: Ooz provider tests are in the main test suite (test_main.c).
 * Mocking Kraken_Decompress requires C++ linker wrapping which is complex.
 * The ooz provider is tested via the regular unit tests with NCS_USE_LIBOOZ.
 */

/*
 * Provider Priority Tests
 */

TEST(provider_priority_native_over_exec) {
    reset_mocks();

    /* Set exec first */
    ncs_compress_set_oodle_exec("ooz -d");
    ASSERT_STR_EQ(ncs_compress_provider_name(), "oodle-exec");

    /* Native should take priority */
    ncs_compress_set_oodle_library("/fake/oodle.so");
    ASSERT_STR_EQ(ncs_compress_provider_name(), "oodle-native");
}

TEST(provider_exec_not_replaced_by_exec_when_native_loaded) {
    reset_mocks();

    /* Load native first */
    ncs_compress_set_oodle_library("/fake/oodle.so");
    ASSERT_STR_EQ(ncs_compress_provider_name(), "oodle-native");

    /* Exec should not replace native */
    ncs_compress_set_oodle_exec("ooz -d");
    ASSERT_STR_EQ(ncs_compress_provider_name(), "oodle-native");
}

TEST_SUITE(mocks) {
    printf("\nMocked Provider Tests:\n");

    /* Native provider tests */
    RUN_TEST(native_provider_init_success);
    RUN_TEST(native_provider_init_dlopen_fail);
    RUN_TEST(native_provider_init_dlsym_fail);
    RUN_TEST(native_provider_detect_kraken);
    RUN_TEST(native_provider_detect_mermaid);
    RUN_TEST(native_provider_detect_selkie);
    RUN_TEST(native_provider_detect_leviathan);
    RUN_TEST(native_provider_detect_null_data);
    RUN_TEST(native_provider_detect_small_data);
    RUN_TEST(native_provider_decompress_success);
    RUN_TEST(native_provider_decompress_fail);
    RUN_TEST(native_provider_cleanup);

    /* Exec provider tests */
    RUN_TEST(exec_provider_init_success);
    RUN_TEST(exec_provider_command_stored);
    RUN_TEST(exec_provider_detect_kraken);
    RUN_TEST(exec_provider_detect_null);

    /* Priority tests */
    RUN_TEST(provider_priority_native_over_exec);
    RUN_TEST(provider_exec_not_replaced_by_exec_when_native_loaded);

    /* Final cleanup */
    reset_mocks();
}
