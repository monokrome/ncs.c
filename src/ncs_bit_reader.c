/* Bit reader for NCS binary sections */

#include "ncs.h"
#include <string.h>

/* Initialize bit reader */
void ncs_bit_reader_init(ncs_bit_reader_t *reader, const uint8_t *data, size_t size) {
    reader->data = data;
    reader->size = size;
    reader->byte_pos = 0;
    reader->bit_pos = 0;
}

/* Read n bits (LSB first) */
uint32_t ncs_bit_reader_read(ncs_bit_reader_t *reader, int n) {
    if (n > 32 || n <= 0) return 0;

    uint32_t result = 0;
    int bits_read = 0;

    while (bits_read < n && reader->byte_pos < reader->size) {
        int remaining_in_byte = 8 - reader->bit_pos;
        int bits_to_read = (remaining_in_byte < (n - bits_read)) ?
                           remaining_in_byte : (n - bits_read);

        uint32_t mask = (1U << bits_to_read) - 1;
        uint8_t byte_val = reader->data[reader->byte_pos];
        uint32_t extracted = (byte_val >> reader->bit_pos) & mask;

        result |= (extracted << bits_read);
        bits_read += bits_to_read;
        reader->bit_pos += bits_to_read;

        if (reader->bit_pos >= 8) {
            reader->bit_pos = 0;
            reader->byte_pos++;
        }
    }

    return result;
}

/* Check if n bits are available */
int ncs_bit_reader_has_bits(ncs_bit_reader_t *reader, int n) {
    size_t total_bits_available = (reader->size - reader->byte_pos) * 8 - reader->bit_pos;
    return (size_t)n <= total_bits_available;
}

/* Get current byte position */
size_t ncs_bit_reader_tell(ncs_bit_reader_t *reader) {
    return reader->byte_pos;
}
