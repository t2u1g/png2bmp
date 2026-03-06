#ifndef __ZLIB_DECOMPRESS_H__
#define __ZLIB_DECOMPRESS_H__
#include <stdint.h>
#include <stdlib.h>

#include "./tools/bit_reader.h"
#include "./tools/ring_buffer.h"

#ifdef __ZLIB_DECOMPRESS_DEBUG__
#include <iostream>
#include <iomanip>
#endif

typedef struct HaffTree {
    uint8_t *tree = NULL;
    size_t tree_size = 0;

    size_t *code_table = NULL;
    size_t table_size = 0;
} HaffTree;

typedef struct DeflateBlockInfo {
    bool is_final_block = false;
    uint8_t type = 0x00;
    uint16_t len = 0x00, reads = 0x00;

    // this member not use other
    HaffTree code_length_tree;

    // truly useful member.
    HaffTree distance_tree;
    HaffTree length_tree;
} DeflateBlockInfo;

#define ZLIB_MAX_LENGTH 264 // it's max_length round to 4 edge.
#define ZLIB_MAX_WINDOW_LENGTH 32767

class ZlibDecompress {
private:
    const size_t H_code_length_table[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    const size_t H_length_extra_table[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    const size_t H_length_base_table[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    const size_t H_distance_extra_table[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    const size_t H_distance_base_table[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};

    // inner function, decompress an block and get byte data.
    uint8_t decompress_block(BitReader &reader, DeflateBlockInfo &info);
    // decompress tree from block begin.
    size_t *decompress_tree(BitReader &reader, DeflateBlockInfo &info, size_t length_table_size);
    // decompress numbers bytes use reader and info
    size_t decompress_word(BitReader &reader, HaffTree &tree);
    // decompress data from continuous un-compress-data-block.
    size_t decompress_words(uint8_t *out, size_t max_bytes);

    size_t code_length_table_available_check(size_t *code_length_table, size_t number);
    // create haffman tree by 01 bag. returns tree max_visit size in haff decode.
    size_t create_haff_tree(size_t *haff_code_table, size_t *code_length_table, uint8_t *(&tree), size_t number);
    // get contaions haff code by every code length.
    void create_haff_code_table(size_t *code_length_table, size_t *haff_code_table, size_t number);
    // warpper for create_haff_tree and create_haff_code_table.
    void wrapper_create_haff_tree(size_t *code_length_table, HaffTree &tree, size_t number);

public:
    RingBuffer buffer;
    BitReader &current;
    // deflate block info for now decompress block;
    DeflateBlockInfo block_info;

    uint8_t window_size, compress_level, *decomp_buffer;

    ZlibDecompress(BitReader &bit_stream);
    ~ZlibDecompress();

    // decompress chunk byte.
    size_t next_words(uint8_t *out, size_t max_bytes);
    // jump to next block.
    size_t next_block();
    // reset decompress, into begin-status.
    uint8_t reset();

};

#endif