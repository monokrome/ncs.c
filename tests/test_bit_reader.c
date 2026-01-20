#include "test_framework.h"
#include "ncs.h"

TEST(bit_reader_init) {
    uint8_t data[] = {0xAB, 0xCD, 0xEF};
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, sizeof(data));

    ASSERT_EQ(reader.data, data);
    ASSERT_EQ(reader.size, 3);
    ASSERT_EQ(reader.byte_pos, 0);
    ASSERT_EQ(reader.bit_pos, 0);
}

TEST(bit_reader_read_single_bits) {
    uint8_t data[] = {0b10110101};  /* LSB first: 1,0,1,0,1,1,0,1 */
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 1);

    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 1);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 0);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 1);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 0);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 1);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 1);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 0);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 1), 1);
}

TEST(bit_reader_read_multi_bits) {
    uint8_t data[] = {0b11110101};  /* Read 4 bits at a time */
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 1);

    /* LSB first: bits 0-3 = 0101 = 5, bits 4-7 = 1111 = 15 */
    ASSERT_EQ(ncs_bit_reader_read(&reader, 4), 5);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 4), 15);
}

TEST(bit_reader_read_across_bytes) {
    uint8_t data[] = {0xFF, 0x00};  /* 11111111 00000000 */
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 2);

    /* Read 4 bits (1111), then 8 bits across boundary (1111 0000 = 0x0F) */
    ASSERT_EQ(ncs_bit_reader_read(&reader, 4), 0x0F);
    ASSERT_EQ(ncs_bit_reader_read(&reader, 8), 0x0F);  /* 4 ones + 4 zeros */
}

TEST(bit_reader_read_full_32_bits) {
    uint8_t data[] = {0x78, 0x56, 0x34, 0x12};  /* Little-endian 0x12345678 */
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 4);

    ASSERT_EQ(ncs_bit_reader_read(&reader, 32), 0x12345678);
}

TEST(bit_reader_read_zero_bits) {
    uint8_t data[] = {0xFF};
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 1);

    ASSERT_EQ(ncs_bit_reader_read(&reader, 0), 0);
    ASSERT_EQ(reader.bit_pos, 0);  /* Position unchanged */
}

TEST(bit_reader_read_invalid_count) {
    uint8_t data[] = {0xFF};
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 1);

    ASSERT_EQ(ncs_bit_reader_read(&reader, 33), 0);  /* > 32 returns 0 */
    ASSERT_EQ(ncs_bit_reader_read(&reader, -1), 0);  /* negative returns 0 */
}

TEST(bit_reader_has_bits) {
    uint8_t data[] = {0xFF, 0xFF};
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 2);

    ASSERT(ncs_bit_reader_has_bits(&reader, 16));
    ASSERT(ncs_bit_reader_has_bits(&reader, 1));
    ASSERT(!ncs_bit_reader_has_bits(&reader, 17));

    ncs_bit_reader_read(&reader, 8);
    ASSERT(ncs_bit_reader_has_bits(&reader, 8));
    ASSERT(!ncs_bit_reader_has_bits(&reader, 9));
}

TEST(bit_reader_tell) {
    uint8_t data[] = {0xFF, 0xFF, 0xFF};
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 3);

    ASSERT_EQ(ncs_bit_reader_tell(&reader), 0);

    ncs_bit_reader_read(&reader, 4);
    ASSERT_EQ(ncs_bit_reader_tell(&reader), 0);  /* Still in byte 0 */

    ncs_bit_reader_read(&reader, 4);
    ASSERT_EQ(ncs_bit_reader_tell(&reader), 1);  /* Now in byte 1 */

    ncs_bit_reader_read(&reader, 16);
    ASSERT_EQ(ncs_bit_reader_tell(&reader), 3);  /* At byte 3 */
}

TEST(bits_required) {
    ASSERT_EQ(ncs_bits_required(0), 1);   /* 0 values still needs 1 bit */
    ASSERT_EQ(ncs_bits_required(1), 1);   /* 0..0 needs 1 bit */
    ASSERT_EQ(ncs_bits_required(2), 1);   /* 0..1 needs 1 bit */
    ASSERT_EQ(ncs_bits_required(3), 2);   /* 0..2 needs 2 bits */
    ASSERT_EQ(ncs_bits_required(4), 2);   /* 0..3 needs 2 bits */
    ASSERT_EQ(ncs_bits_required(5), 3);   /* 0..4 needs 3 bits */
    ASSERT_EQ(ncs_bits_required(8), 3);   /* 0..7 needs 3 bits */
    ASSERT_EQ(ncs_bits_required(9), 4);   /* 0..8 needs 4 bits */
    ASSERT_EQ(ncs_bits_required(256), 8); /* 0..255 needs 8 bits */
    ASSERT_EQ(ncs_bits_required(257), 9); /* 0..256 needs 9 bits */
}

TEST(bit_reader_read_index) {
    uint8_t data[] = {0b00000111};  /* Value 7 in first 4 bits */
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 1);

    /* Table size 16 needs 4 bits */
    ASSERT_EQ(ncs_bit_reader_read_index(&reader, 16), 7);
}

TEST(bit_reader_read_bit) {
    uint8_t data[] = {0b00000101};  /* Bits: 1, 0, 1, 0, 0, 0, 0, 0 */
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 1);

    ASSERT_EQ(ncs_bit_reader_read_bit(&reader), 1);
    ASSERT_EQ(ncs_bit_reader_read_bit(&reader), 0);
    ASSERT_EQ(ncs_bit_reader_read_bit(&reader), 1);
    ASSERT_EQ(ncs_bit_reader_read_bit(&reader), 0);
}

TEST(bit_reader_align) {
    uint8_t data[] = {0xFF, 0xAA};
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 2);

    /* Read 3 bits, then align to next byte */
    ncs_bit_reader_read(&reader, 3);
    ASSERT_EQ(reader.byte_pos, 0);
    ASSERT_EQ(reader.bit_pos, 3);

    ncs_bit_reader_align(&reader);
    ASSERT_EQ(reader.byte_pos, 1);
    ASSERT_EQ(reader.bit_pos, 0);

    /* Align when already aligned should be no-op */
    ncs_bit_reader_align(&reader);
    ASSERT_EQ(reader.byte_pos, 1);
    ASSERT_EQ(reader.bit_pos, 0);
}

TEST(bit_reader_end_of_data) {
    uint8_t data[] = {0xFF};
    ncs_bit_reader_t reader;

    ncs_bit_reader_init(&reader, data, 1);

    /* Read all 8 bits */
    ncs_bit_reader_read(&reader, 8);

    /* Reading past end should return 0 */
    ASSERT_EQ(ncs_bit_reader_read(&reader, 8), 0);
}

TEST_SUITE(bit_reader) {
    printf("Bit Reader Tests:\n");
    RUN_TEST(bit_reader_init);
    RUN_TEST(bit_reader_read_single_bits);
    RUN_TEST(bit_reader_read_multi_bits);
    RUN_TEST(bit_reader_read_across_bytes);
    RUN_TEST(bit_reader_read_full_32_bits);
    RUN_TEST(bit_reader_read_zero_bits);
    RUN_TEST(bit_reader_read_invalid_count);
    RUN_TEST(bit_reader_has_bits);
    RUN_TEST(bit_reader_tell);
    RUN_TEST(bits_required);
    RUN_TEST(bit_reader_read_index);
    RUN_TEST(bit_reader_read_bit);
    RUN_TEST(bit_reader_align);
    RUN_TEST(bit_reader_end_of_data);
}
