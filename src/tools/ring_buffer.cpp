#include "ring_buffer.h"

RingBuffer::RingBuffer(size_t size) : buffer_size(size), free_size(size) {
    uint8_t *p_buff = (uint8_t *)calloc(size + 1, sizeof(uint8_t));
    assert(NULL != p_buff);

    this->p_read = this->p_write = p_buff;
    this->p_end = p_buff + size + 1;
    this->p_data = p_buff;

    return;
}

RingBuffer::~RingBuffer() {
    if (this->p_data) {
        free(this->p_data);
    }

    return;
}

// write [0, buffer_size] bytes data to buffer.
size_t RingBuffer::write(uint8_t *data, size_t write_bytes, bool ignore) {
    assert(true == ignore);
    if ((!ignore && write_bytes > this->free_size) || write_bytes > this->buffer_size) {
        return 0;
    }
    uint8_t *p_write_end = this->p_write + write_bytes;
    if (!(p_write_end < this->p_end)) {
        p_write_end -= (this->buffer_size + 1);
    }
    if (p_write_end < this->p_write) {
        memcpy(this->p_write, data, this->p_end - this->p_write);
        memcpy(this->p_data, data + (this->p_end - this->p_write), p_write_end - this->p_data);
    } else {
        memcpy(this->p_write, data, write_bytes);
    }

    this->p_write = p_write_end;
    // if must implement the ignore flag, change it.
    if (write_bytes > this->free_size) {
        this->p_read = p_write_end + 1;
        if (this->p_read == this->p_end) {
            this->p_read = this->p_data;
        }
        this->free_size = 0;
    } else {
        this->free_size -= write_bytes;
    }

    return write_bytes;
}

// peek.
size_t RingBuffer::read(uint8_t *data, uint64_t index, size_t max_bytes) {
    size_t usage_size = this->buffer_size - this->free_size;
    if (0 != (index & 0x8000000000000000ULL)) {
        index += usage_size;
    } // index is an negiv number.
    if (index >= usage_size) {
        return 0;
    } else if (max_bytes > usage_size - index) {
        max_bytes = usage_size - index;
    }
    uint8_t *m_p_read = this->p_read + index;
    if (!(m_p_read < this->p_end)) {
        m_p_read -= (this->buffer_size + 1);
    }
    uint8_t *p_read_end = m_p_read + max_bytes;
    if (!(p_read_end < this->p_end)) {
        p_read_end -= (this->buffer_size + 1);
        memcpy(data, m_p_read, this->p_end - m_p_read);
        memcpy(data + (this->p_end - m_p_read), this->p_data, p_read_end - this->p_data);
    } else {
        memcpy(data, m_p_read, max_bytes);
    }

    return max_bytes;
}

size_t RingBuffer::write_byte(uint8_t data, bool ignore) {
    assert(true == ignore); // not implement.
    *this->p_write = data;
    this->p_write++;
    if (this->p_write == this->p_end) {
        this->p_write = this->p_data;
    }
    if (this->p_read == this->p_write) {
        this->p_read++;
        if (this->p_read == this->p_end) {
            this->p_read = this->p_data;
        }
    }
    if (0 != this->free_size) {
        this->free_size--;
    }
    return 1;
}

uint8_t RingBuffer::reset() {
    // XXX: not set zero.
    // memset(this->p_data, 0, this->buffer_size + 1);
    this->p_read = this->p_write = this->p_data;
    this->free_size = this->buffer_size;

    return 0;
}
