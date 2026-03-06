#include "bit_reader.h"

BitReader::BitReader(uint8_t *data, size_t size) :
    p_data(data), p_current(data) {
    this->p_end = this->p_data + size;

    return;
}

BitReader::BitReader(std::shared_ptr<std::queue<uint8_t *>> queue) :
    p_data(NULL), p_current(NULL) {
    assert(NULL != queue.get() && 0 != queue->size() && 0 == queue->size() % 2);

    this->p_queue = queue;
    this->p_data = queue->front();
    queue->pop();
    this->p_current = this->p_data;
    this->p_end = queue->front();
    queue->pop();

    return;
}

#define READ_BITS(x, y) (((x) >> y) & 0x01)

uint8_t BitReader::read_bit() {
    if (this->p_current == this->p_end) {
        this->read_end = false;
        return 0x00;
    } //
    uint8_t ret = READ_BITS(*this->p_current, this->p_bits);
    this->p_bits = (this->p_bits + 1) & 0x07;
    if (0x00 == this->p_bits) {
        this->p_current++;
        this->read_end = (this->p_current == this->p_end);
        if (this->read_end) {
            this->to_next_block();
        }
    }

    return ret;
}

#undef READ_BITS

uint64_t BitReader::read_bits(size_t bit_number) {
    uint64_t ret = 0x00;
    for (size_t i = 0; i < bit_number; i++) {
        ret |= (this->read_bit() << i);
    }

    return ret;
}

uint8_t *BitReader::read_bytes(uint8_t *data, size_t byte_number) {
    if (NULL != data) {
        for (size_t i = 0; i < byte_number; i++) {
            data[i] = this->read_bits(8);
        }
    } else {
        for (size_t i = 0; i < byte_number; i++) {
            this->read_bits(8);
        }
    }

    return data;
}

uint8_t *reverse_bytes_inner(uint8_t *dst, const uint8_t *source, size_t size) {
    for (size_t i = 0; i < size; i++) {
        dst[i] = source[size - i - 1];
    }

    return dst;
}

template <typename T>
T BitReader::read_unumber() {
    T tmp, ret = 0;

    if (0x00 != this->p_bits) {
        this->to_next_byte();
    }
    this->read_bytes((uint8_t *)&tmp, sizeof(T));
    reverse_bytes_inner((uint8_t *)&ret, (uint8_t *)&tmp, sizeof(T));

    return ret;
}

void BitReader::reset_bit_point() {
    this->p_bits = 0x00;
}

void BitReader::reset_byte_point() {
    this->read_end = false;
    this->p_bits = 0x00;
    this->p_current = this->p_data;
}

// usless in decompress zlib bit-stream.
void BitReader::to_next_byte() {
    if (this->p_current == this->p_end) {
        this->to_next_block();
        return;
    }
    this->p_bits = 0x00;
    this->p_current++;
}

void BitReader::to_next_block() {
    if (NULL == this->p_queue.get() || 0 == this->p_queue->size()) {
        return;
    }
    this->p_data = this->p_queue->front();
    this->p_queue->pop();
    this->p_end = this->p_queue->front();
    this->p_queue->pop();
    this->reset_byte_point();

    // if (this->p_queue->size() == 760) {
    //     __debugbreak();
    // } // XXX: debug use it.
}

template uint16_t BitReader::read_unumber<uint16_t>();