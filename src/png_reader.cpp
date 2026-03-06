#include "png_reader.h"

uint8_t *reverse_bytes(uint8_t *dst, const uint8_t *source, size_t size) {
    for (size_t i = 0; i < size; i++) {
        dst[i] = source[size - i - 1];
    }

    return dst;
}

PngReader::PngReader(uint8_t *png_file_map_view, size_t view_size) :
    p_origin_data(png_file_map_view), origin_data_size(view_size), width(0), heigh(0),
    p_block_queue(std::make_shared<std::queue<uint8_t *>>()) {
    static const uint8_t png_header[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    assert(0 == strncmp((const char *)png_header, (const char *)png_file_map_view, 8));

    uint8_t *p_type_code, *p_data;
    uint32_t length;
    length = this->get_data_block_info(p_origin_data + 8, p_type_code, p_data);
    reverse_bytes((uint8_t *)&this->width, (const uint8_t *)p_data, 4);
    reverse_bytes((uint8_t *)&this->heigh, (const uint8_t *)p_data + 4, 4);
    this->type = p_data[9];
    assert(this->type == 0 || this->type == 2); // only support TrueColor or gray.
    this->bit_count = (p_data[9] == 0 ? p_data[8] : (p_data[8] * 3));
    if (this->type == 0) {
        assert(this->bit_count == 8); // only support 8-bit gray.
    }
    this->interlace = p_data[12];

    uint8_t *ptr_max = this->p_origin_data + view_size;
    while (ptr_max > p_data + length + 12
           && 0 != strncmp((const char *)p_type_code, "IDAT", 4)) {
        p_data += (length + 4);
        length = this->get_data_block_info(p_data, p_type_code, p_data);
    }
    assert(ptr_max > p_data + length + 12);
    this->first_data_block_size = length;
    this->p_first_data_block = p_data;

    while (ptr_max > p_data + length + 12
           && 0 == strncmp((const char *)p_type_code, "IDAT", 4)) {
        this->p_block_queue->push(p_data);
        this->p_block_queue->push(p_data + length);
        p_data += (length + 4);
        length = this->get_data_block_info(p_data, p_type_code, p_data);
    }

    return;
}

uint32_t PngReader::get_data_block_info(uint8_t *p_block, uint8_t *(&p_type_code), uint8_t *(&p_data)) {
    assert(NULL != p_block);
    uint32_t length = 0;
    reverse_bytes((uint8_t *)&length, p_block, 4);
    p_type_code = p_block + 4;
    p_data = p_type_code + 4;

    return length;
}

uint8_t predict_pixel(uint8_t a, uint8_t b, uint8_t c) {
    int p, pa, pb, pc;
    p = (int)a + (int)b - (int)c;
    pa = abs(p - (int)a);
    pb = abs(p - (int)b);
    pc = abs(p - (int)c);
    if (pa <= pb && pa <= pc)
        return a;
    else if (pb <= pc)
        return b;
    return c;
}

size_t PngReader::defilter_png_origin_data(uint8_t *origin, uint8_t *out)
{
    uint64_t zero = 0ULL;
    size_t origin_stride = (((this->bit_count * this->width + 7) & ~7) >> 3) + 1;
    size_t out_stride = (origin_stride + 2) & ~3;
    const size_t stride = this->bit_count >= 8 ? (this->bit_count >> 3) : 1;
    uint8_t* origin_line = origin, *out_line = out, *p_zero = (uint8_t*)&zero;
    this->defilter(p_zero, p_zero, p_zero, &origin_line[1], &out_line[0], origin_line[0], stride);
    for (size_t i = 1; i < this->width; i++) {
        this->defilter(&out_line[(i - 1) * stride], p_zero, p_zero, &origin_line[i * stride + 1],
                        &out_line[i * stride], origin_line[0], stride);
    }
    origin_line += origin_stride, out_line += out_stride;
    for (size_t i = 1; i < this->heigh; i++) {
        uint8_t *last_line = out_line - out_stride;
        this->defilter(p_zero, &last_line[0], p_zero, &origin_line[1], &out_line[0], origin_line[0], stride);
        for (size_t j = 1; j < this->width; j++) {
            this->defilter(&out_line[(j - 1) * stride], &last_line[j * stride], &last_line[j * stride - 1],
                            &origin_line[j * stride + 1], &out_line[j * stride], origin_line[0], stride);
        }
        origin_line += origin_stride, out_line += out_stride;
    }
    return 0;
}

size_t PngReader::defilter(uint8_t *a, uint8_t *b, uint8_t *c, uint8_t *x,
                           uint8_t *out, uint8_t type, const size_t stride) {
    for (size_t i = 0; i < stride; i++) {
        switch (type)
        {
        case 0: out[i] = x[i]; break;
        case 1: out[i] = x[i] + a[i]; break;
        case 2: out[i] = x[i] + b[i]; break;
        case 3: out[i] = x[i] + ((a[i] + b[i]) >> 1); break;
        case 4: out[i] = x[i] + predict_pixel(a[i], b[i], c[i]); break;
        default:
            assert(NULL == "filter-type error.");
            break;
        }
    }
    return 0;
}