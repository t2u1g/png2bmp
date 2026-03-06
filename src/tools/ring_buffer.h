#ifndef __RING_BUFFER_H__
#define __RING_BUFFER_H__
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <cassert>

class RingBuffer {
private:
public:
    uint8_t *p_data, *p_end;
    uint8_t *p_read, *p_write;
    size_t buffer_size, free_size;

    RingBuffer(size_t size);
    RingBuffer(RingBuffer &&rhs) = delete;
    ~RingBuffer();

    // write write_bytes from *data to buffer, if ignore, disable override check.
    size_t write(uint8_t *data, size_t write_bytes, bool ignore = true);
    // read read_bytes from buffer[index] to *data, read_bytes <= max_bytes.
    size_t read(uint8_t *data, uint64_t index, size_t max_bytes);
    
    size_t write_byte(uint8_t data, bool ignore = true);
    uint8_t reset();
};

#endif