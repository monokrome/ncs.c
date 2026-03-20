#include "test_framework.h"
#include "ncs_stream.h"
#include "ncs.h"

/* --- Memory reader tests --- */

TEST(mem_reader_basic) {
    uint8_t data[] = {1, 2, 3, 4, 5};
    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, data, sizeof(data));
    ncs_reader_t reader = ncs_reader_from_mem(&mr);

    uint8_t buf[3];
    int n = reader.read(reader.ctx, buf, 3);
    ASSERT_EQ(n, 3);
    ASSERT_EQ(buf[0], 1);
    ASSERT_EQ(buf[1], 2);
    ASSERT_EQ(buf[2], 3);

    n = reader.read(reader.ctx, buf, 3);
    ASSERT_EQ(n, 2);
    ASSERT_EQ(buf[0], 4);
    ASSERT_EQ(buf[1], 5);

    n = reader.read(reader.ctx, buf, 3);
    ASSERT_EQ(n, 0);
}

TEST(reader_read_exact) {
    uint8_t data[] = {1, 2, 3, 4, 5};
    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, data, sizeof(data));
    ncs_reader_t reader = ncs_reader_from_mem(&mr);

    uint8_t buf[5];
    ASSERT_EQ(ncs_reader_read_exact(&reader, buf, 5), 0);
    ASSERT_EQ(buf[0], 1);
    ASSERT_EQ(buf[4], 5);

    ASSERT_EQ(ncs_reader_read_exact(&reader, buf, 1), -1);
}

/* --- Streaming bit reader vs slice bit reader --- */

TEST(stream_bit_reader_matches_slice) {
    uint8_t data[] = {0xAB, 0xCD, 0xEF, 0x12, 0x34, 0x56, 0x78, 0x9A};

    ncs_bit_reader_t slice;
    ncs_bit_reader_init(&slice, data, sizeof(data));

    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, data, sizeof(data));
    ncs_stream_bit_reader_t stream;
    ncs_stream_bit_reader_init(&stream, ncs_reader_from_mem(&mr));

    ASSERT_EQ(ncs_bit_reader_read(&slice, 1),
              ncs_stream_bit_reader_read(&stream, 1));
    ASSERT_EQ(ncs_bit_reader_read(&slice, 3),
              ncs_stream_bit_reader_read(&stream, 3));
    ASSERT_EQ(ncs_bit_reader_read(&slice, 8),
              ncs_stream_bit_reader_read(&stream, 8));
    ASSERT_EQ(ncs_bit_reader_read(&slice, 16),
              ncs_stream_bit_reader_read(&stream, 16));
    ASSERT_EQ(ncs_bit_reader_read(&slice, 7),
              ncs_stream_bit_reader_read(&stream, 7));
    ASSERT_EQ(ncs_bit_reader_read(&slice, 4),
              ncs_stream_bit_reader_read(&stream, 4));
}

TEST(stream_bit_reader_align) {
    uint8_t data[] = {0xFF, 0xAA, 0x55};

    ncs_bit_reader_t slice;
    ncs_bit_reader_init(&slice, data, sizeof(data));

    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, data, sizeof(data));
    ncs_stream_bit_reader_t stream;
    ncs_stream_bit_reader_init(&stream, ncs_reader_from_mem(&mr));

    ncs_bit_reader_read(&slice, 3);
    ncs_stream_bit_reader_read(&stream, 3);

    ncs_bit_reader_align(&slice);
    ncs_stream_bit_reader_align(&stream);

    ASSERT_EQ(ncs_bit_reader_read(&slice, 8),
              ncs_stream_bit_reader_read(&stream, 8));
}

TEST(stream_bit_reader_has_bits) {
    uint8_t data[] = {0xFF, 0xFF};

    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, data, sizeof(data));
    ncs_stream_bit_reader_t stream;
    ncs_stream_bit_reader_init(&stream, ncs_reader_from_mem(&mr));

    ASSERT(ncs_stream_bit_reader_has_bits(&stream, 16));
    ASSERT(!ncs_stream_bit_reader_has_bits(&stream, 17));

    ncs_stream_bit_reader_read(&stream, 8);
    ASSERT(ncs_stream_bit_reader_has_bits(&stream, 8));
    ASSERT(!ncs_stream_bit_reader_has_bits(&stream, 9));
}

TEST(stream_bit_reader_tell) {
    uint8_t data[] = {0xFF, 0xFF, 0xFF};

    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, data, sizeof(data));
    ncs_stream_bit_reader_t stream;
    ncs_stream_bit_reader_init(&stream, ncs_reader_from_mem(&mr));

    ASSERT_EQ(ncs_stream_bit_reader_tell(&stream), 0);
    ncs_stream_bit_reader_read(&stream, 4);
    ASSERT_EQ(ncs_stream_bit_reader_tell(&stream), 0);
    ncs_stream_bit_reader_read(&stream, 4);
    ASSERT_EQ(ncs_stream_bit_reader_tell(&stream), 1);
}

TEST(stream_bit_reader_read_full_32) {
    uint8_t data[] = {0x78, 0x56, 0x34, 0x12};

    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, data, sizeof(data));
    ncs_stream_bit_reader_t stream;
    ncs_stream_bit_reader_init(&stream, ncs_reader_from_mem(&mr));

    ASSERT_EQ(ncs_stream_bit_reader_read(&stream, 32), 0x12345678);
}

/* --- Vtable interface tests --- */

TEST(vtable_slice_matches_direct) {
    uint8_t data[] = {0xAB, 0xCD, 0xEF, 0x12};

    ncs_bit_reader_t r1, r2;
    ncs_bit_reader_init(&r1, data, sizeof(data));
    ncs_bit_reader_init(&r2, data, sizeof(data));

    ncs_bit_read_if_t rif = ncs_bit_read_if_from_slice(&r2);

    ASSERT_EQ(ncs_bit_reader_read(&r1, 5), rif.read_bits(rif.ctx, 5));
    ASSERT_EQ(ncs_bit_reader_read(&r1, 11), rif.read_bits(rif.ctx, 11));
    ASSERT_EQ(ncs_bit_reader_has_bits(&r1, 16), rif.has_bits(rif.ctx, 16));
    ASSERT_EQ(ncs_bit_reader_tell(&r1), rif.tell(rif.ctx));
}

TEST(vtable_stream_matches_direct) {
    uint8_t data[] = {0xAB, 0xCD, 0xEF, 0x12};

    ncs_mem_reader_t mr1, mr2;
    ncs_mem_reader_init(&mr1, data, sizeof(data));
    ncs_mem_reader_init(&mr2, data, sizeof(data));

    ncs_stream_bit_reader_t s1, s2;
    ncs_stream_bit_reader_init(&s1, ncs_reader_from_mem(&mr1));
    ncs_stream_bit_reader_init(&s2, ncs_reader_from_mem(&mr2));

    ncs_bit_read_if_t rif = ncs_bit_read_if_from_stream(&s2);

    ASSERT_EQ(ncs_stream_bit_reader_read(&s1, 5), rif.read_bits(rif.ctx, 5));
    ASSERT_EQ(ncs_stream_bit_reader_read(&s1, 11), rif.read_bits(rif.ctx, 11));
    ASSERT_EQ(ncs_stream_bit_reader_has_bits(&s1, 16), rif.has_bits(rif.ctx, 16));
    ASSERT_EQ(ncs_stream_bit_reader_tell(&s1), rif.tell(rif.ctx));
}

/*
 * Synthetic NCS payload test:
 * Build a minimal valid decompressed NCS payload and parse it
 * both via slice (existing API) and stream, verifying identical results.
 *
 * Payload layout:
 *   [Payload header 16B]
 *   [Header strings: type_name + null]
 *   [Type code table: count(1B), index_count(2B), codes, bit matrix]
 *   [String blocks: 1 block with 2 strings]
 *   [Binary section: type table + 1 record with 1 entry]
 */

static size_t build_synthetic_payload(uint8_t *buf, size_t bufsize) {
    size_t pos = 0;

    /*
     * We need a payload that both ncs_parse_header + ncs_parse_strings + ncs_decode_data
     * can parse (slice path), and ncs_stream_parse can parse (stream path).
     */

    /* Payload header: entry_count=1, flags=0, string_bytes=4 ("inv\0"), reserved=0 */
    buf[pos++] = 1; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;  /* entry_count */
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;  /* flags */
    buf[pos++] = 4; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;  /* string_bytes */
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;  /* reserved */

    /* Header strings: "inv\0" */
    buf[pos++] = 'i'; buf[pos++] = 'n'; buf[pos++] = 'v'; buf[pos++] = 0;

    /* Type code table header: type_code_count=2, type_index_count=2 */
    buf[pos++] = 2;   /* type_code_count */
    buf[pos++] = 2;   /* type_index_count low byte */
    buf[pos++] = 0;   /* type_index_count high byte */

    /* Format codes: "ab" */
    buf[pos++] = 'a';
    buf[pos++] = 'b';

    /* Bit matrix: 2 rows x 2 cols = 4 bits = 1 byte */
    /* Row 0: [1,0], Row 1: [0,1] → bits: 1,0,0,1 → byte: 0b00001001 = 0x09 */
    buf[pos++] = 0x09;

    /*
     * String block 0 (values): 2 strings "hello\0world\0"
     * Header: declared_count=2, flags=0, byte_length=12
     */
    buf[pos++] = 2; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;   /* declared_count */
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;   /* flags */
    buf[pos++] = 12; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;  /* byte_length low */
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;   /* byte_length high */
    /* String data */
    memcpy(buf + pos, "hello\0world\0", 12); pos += 12;

    /* String block 1 (kinds): empty */
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;
    buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0; buf[pos++] = 0;

    /*
     * Binary section: type table + records
     * All bit-packed from here.
     *
     * Type table:
     *   type_count = 2 (16 bits LE: 0x02, 0x00)
     *   Row 0: code_mask bits [1,0] + flags=0x01 (KIND_VALUE)
     *   Row 1: code_mask bits [0,1] + flags=0x03 (KIND_STRUCT)
     *
     * Record: one entry
     *   opcode = NCS_OP_NODE (2, 2 bits: 10)
     *   key = string index 0 ("hello") (1 bit for table_size=2: 0)
     *   node: type_index = 0 (1 bit: 0), kind=VALUE → string index 1 ("world") (1 bit: 1)
     *   opcode = NCS_OP_END (0, 2 bits: 00)
     *
     * Bit stream (LSB first within each byte):
     *   Type table: 16 bits type_count=2: 00000010 00000000
     *               Row 0: code bits [1,0] = 1,0; flags 0x01 = 00000001
     *               Row 1: code bits [0,1] = 0,1; flags 0x03 = 00000011
     *   Record:     opcode 10, key 0, type 0, value 1, opcode 00
     *               = 10 0 0 1 00 = 10001 00 (padded)
     *
     * Let me pack this carefully:
     *   Byte 0: type_count bits 0-7:  00000010 = 0x02
     *   Byte 1: type_count bits 8-15: 00000000 = 0x00
     *   Byte 2: row0 code[0]=1, code[1]=0, flags[0..5]=100000 → 10 100000 → wait
     *
     * Actually let me pack bit by bit:
     * Bit 0-15: type_count=2 → 0100000000000000 (LSB first: bit0=0,bit1=1,rest=0)
     * Bit 16: row0 code[0] = 1
     * Bit 17: row0 code[1] = 0
     * Bit 18-25: row0 flags = 0x01 → 10000000 (LSB first)
     * Bit 26: row1 code[0] = 0
     * Bit 27: row1 code[1] = 1
     * Bit 28-35: row1 flags = 0x03 → 11000000 (LSB first)
     * Bit 36-37: opcode = 2 → 01 (LSB first)
     * Bit 38: key index = 0 (1 bit, table_size=2) → 0
     * Bit 39: type_index = 0 (1 bit, types_count=2) → 0
     * Bit 40: value string index = 1 (1 bit) → 1
     * Bit 41-42: opcode = 0 → 00
     *
     * Pack into bytes (LSB first):
     * Byte 0 (bits 0-7):   01000000 → wait, bit0=0,bit1=1,bits2-7=0 → 00000010 = 0x02
     * Byte 1 (bits 8-15):  00000000 = 0x00
     * Byte 2 (bits 16-23): bit16=1, bit17=0, bits18-23=flags[0..5]=1,0,0,0,0,0
     *                       = 1 0 1 0 0 0 0 0 = 0b00000101 = 0x05
     * Byte 3 (bits 24-31): bits24-25=flags[6..7]=0,0, bit26=0, bit27=1,
     *                       bits28-31=flags2[0..3]=1,1,0,0
     *                       = 0 0 0 1 1 1 0 0 = 0b00111000 → wait
     *
     * Let me be more careful. Bits are packed LSB first:
     * bits 24-25: row0 flags bits 6,7 = 0,0
     * bit 26: row1 code[0] = 0
     * bit 27: row1 code[1] = 1
     * bits 28-35: row1 flags = 0x03 = bits: 1,1,0,0,0,0,0,0 (LSB first)
     * So bits 28-31: 1,1,0,0
     *
     * Byte 3 (bits 24-31): 0,0,0,1,1,1,0,0 = 0b00111000... no.
     *
     * Position within byte = bit_index % 8, byte = bit_index / 8
     * Bit 24 → byte 3, pos 0
     * Bit 25 → byte 3, pos 1
     * Bit 26 → byte 3, pos 2
     * Bit 27 → byte 3, pos 3
     * Bit 28 → byte 3, pos 4
     * Bit 29 → byte 3, pos 5
     * Bit 30 → byte 3, pos 6
     * Bit 31 → byte 3, pos 7
     *
     * Values: 0, 0, 0, 1, 1, 1, 0, 0
     * Byte 3 = bit0=0,bit1=0,bit2=0,bit3=1,bit4=1,bit5=1,bit6=0,bit7=0
     *        = 0b00111000 = 0x38
     *
     * Byte 4 (bits 32-39): bits 32-35: row1 flags bits 4,5,6,7 = 0,0,0,0
     *                       bit 36: opcode bit 0 = 0
     *                       bit 37: opcode bit 1 = 1
     *                       bit 38: key = 0
     *                       bit 39: type = 0
     * Byte 4 = 0,0,0,0,0,1,0,0 = 0b00000100... wait
     * = 0b00100000... no let me just lay it out:
     * pos0=0, pos1=0, pos2=0, pos3=0, pos4=0, pos5=1, pos6=0, pos7=0
     * = 0x20... hmm
     *
     * Actually: opcode=2 in binary is 10. LSB first means bit0=0, bit1=1.
     * So bit 36 = 0, bit 37 = 1.
     *
     * Byte 4: bits 32-39
     *   32: flags2[4]=0, 33: flags2[5]=0, 34: flags2[6]=0, 35: flags2[7]=0
     *   36: opcode[0]=0, 37: opcode[1]=1, 38: key=0, 39: type=0
     * = 0,0,0,0,0,1,0,0 = 0b00100000 = 0x20
     *
     * Byte 5 (bits 40-47): bit 40: value=1
     *                       bits 41-42: end opcode = 0,0
     *                       bits 43-47: padding = 0
     * = 1,0,0,0,0,0,0,0 = 0b00000001 = 0x01
     */
    size_t binary_start = pos;
    buf[pos++] = 0x02;  /* type_count LSB */
    buf[pos++] = 0x00;  /* type_count MSB */
    buf[pos++] = 0x05;  /* row0: code[0]=1, code[1]=0, flags[0-5]=1,0,0,0,0,0 */
    buf[pos++] = 0x38;  /* row0 flags[6-7]=0,0; row1: code[0]=0, code[1]=1, flags[0-3]=1,1,0,0 */
    buf[pos++] = 0x20;  /* row1 flags[4-7]=0,0,0,0; opcode=0,1; key=0; type=0 */
    buf[pos++] = 0x01;  /* value=1; end_opcode=0,0; padding */

    (void)binary_start;
    (void)bufsize;
    return pos;
}

TEST(stream_parse_synthetic) {
    uint8_t payload[256];
    size_t payload_len = build_synthetic_payload(payload, sizeof(payload));
    ASSERT(payload_len > 0);

    /* Stream parse */
    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, payload, payload_len);
    ncs_reader_t reader = ncs_reader_from_mem(&mr);

    ncs_stream_result_t result;
    int rc = ncs_stream_parse(&reader, &result);
    ASSERT_EQ(rc, 0);

    ASSERT(result.type_name != NULL);
    ASSERT_STR_EQ(result.type_name, "inv");
    ASSERT(result.format_code != NULL);
    ASSERT_STR_EQ(result.format_code, "ab");
    ASSERT_EQ(result.strings.count, 2);
    ASSERT_STR_EQ(result.strings.strings[0], "hello");
    ASSERT_STR_EQ(result.strings.strings[1], "world");
    ASSERT_EQ(result.data.count, 1);
    ASSERT_EQ(result.data.records[0].count, 1);
    ASSERT_STR_EQ(result.data.records[0].entries[0].key, "hello");
    ASSERT(result.data.records[0].entries[0].node != NULL);
    ASSERT_EQ(result.data.records[0].entries[0].node->kind, NCS_KIND_VALUE);
    ASSERT_STR_EQ(result.data.records[0].entries[0].node->value.string, "world");

    ncs_stream_result_free(&result);
}

TEST(stream_vs_slice_synthetic) {
    uint8_t payload[256];
    size_t payload_len = build_synthetic_payload(payload, sizeof(payload));
    ASSERT(payload_len > 0);

    /* Stream parse */
    ncs_mem_reader_t mr;
    ncs_mem_reader_init(&mr, payload, payload_len);
    ncs_reader_t reader = ncs_reader_from_mem(&mr);
    ncs_stream_result_t stream_result;
    ASSERT_EQ(ncs_stream_parse(&reader, &stream_result), 0);

    /* Slice parse: build an ncs_file_t from the same payload */
    ncs_file_t ncs;
    memset(&ncs, 0, sizeof(ncs));
    ncs.data = malloc(payload_len);
    memcpy(ncs.data, payload, payload_len);
    ncs.size = payload_len;

    ASSERT_EQ(ncs_parse_header(&ncs), 0);
    ASSERT_EQ(ncs_parse_strings(&ncs, 0), 0);

    ncs_data_t slice_data;
    ASSERT_EQ(ncs_decode_data(&ncs, &slice_data), 0);

    /* Compare results */
    ASSERT_EQ(stream_result.data.count, slice_data.count);
    ASSERT_EQ(stream_result.strings.count, ncs.strings.count);

    for (size_t i = 0; i < stream_result.strings.count; i++) {
        ASSERT_STR_EQ(stream_result.strings.strings[i], ncs.strings.strings[i]);
    }

    ASSERT_EQ(stream_result.data.records[0].count, slice_data.records[0].count);
    ASSERT_STR_EQ(stream_result.data.records[0].entries[0].key,
                  slice_data.records[0].entries[0].key);

    ncs_stream_result_free(&stream_result);
    ncs_free_data(&slice_data);
    free(ncs.data);
    free(ncs.header.type_name);
    free(ncs.header.format_code);
    if (ncs.strings.strings) {
        for (size_t i = 0; i < ncs.strings.count; i++) free(ncs.strings.strings[i]);
        free(ncs.strings.strings);
    }
    free(ncs.strings.offsets);
}

TEST_SUITE(stream) {
    printf("Streaming Tests:\n");
    RUN_TEST(mem_reader_basic);
    RUN_TEST(reader_read_exact);
    RUN_TEST(stream_bit_reader_matches_slice);
    RUN_TEST(stream_bit_reader_align);
    RUN_TEST(stream_bit_reader_has_bits);
    RUN_TEST(stream_bit_reader_tell);
    RUN_TEST(stream_bit_reader_read_full_32);
    RUN_TEST(vtable_slice_matches_direct);
    RUN_TEST(vtable_stream_matches_direct);
    RUN_TEST(stream_parse_synthetic);
    RUN_TEST(stream_vs_slice_synthetic);
}
