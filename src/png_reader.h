#ifndef __PNG_READER_H__
#define __PNG_READER_H__
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include <iostream>
#include <cassert>
#include <queue>


class PngReader {
private:
public:
    // note: do not free it, it get from outside.
    uint8_t *p_origin_data;

    uint8_t *p_first_data_block;
    size_t first_data_block_size;
    std::shared_ptr<std::queue<uint8_t *>> p_block_queue;

    size_t width, heigh, origin_data_size;
    uint8_t bit_count, type, interlace;

    PngReader(uint8_t *png_file_map_view, size_t view_size);
    // we cannot free point in inside(p_origin_data and p_decompress_data)
    ~PngReader() = default;

    // this func returns png section length and data pointer of section.
    uint32_t get_data_block_info(uint8_t *p_block, uint8_t *(&p_type_code), uint8_t *(&p_data));
    size_t defilter_png_origin_data(uint8_t *origin, uint8_t *out);
    size_t defilter(uint8_t *a, uint8_t *b, uint8_t *c, uint8_t *x, 
                    uint8_t *out, uint8_t type, const size_t stride);
};

#endif