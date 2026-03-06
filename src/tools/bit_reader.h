#ifndef __BIT_READER_H__
#define __BIT_READER_H__
#include <stdint.h>

#include <iostream>
#include <cassert>
#include <queue>

class BitReader {
private:
public:
    bool read_end = false;
    uint8_t p_bits = 0;
    uint8_t *p_data, *p_current, *p_end;
    std::shared_ptr<std::queue<uint8_t *>> p_queue;

    BitReader(uint8_t *data, size_t size);
    BitReader(std::shared_ptr<std::queue<uint8_t *>> queue);
    BitReader(BitReader &&rhs) = delete;
    ~BitReader() = default;

    // read an bit from stream.
    uint8_t read_bit();
    // bit number cannot over 64.
    uint64_t read_bits(size_t bit_number);
    uint8_t *read_bytes(uint8_t *data, size_t byte_number);

    // read big endian format data as number
    template <typename T>
    T read_unumber();

    // reset bit point to this byte's begin.
    void reset_bit_point();
    // reset byte point to this memory's begin.
    void reset_byte_point();

    // only use in bits read, ignore last bits on this byte.
    // and goto next byte.
    void to_next_byte();
    // jump to next data block in queue.
    void to_next_block();
};

#endif