#include "zlib_decompress.h"

#ifdef __ZLIB_DECOMPRESS_DEBUG__

#define READ_INDEX(t, i) (((t)[(i) / 8] >> ((i) % 8)) & 0x01)
#define TREE_RANGE_CHECK(t, r, i) (((i) * 2 + 2 < (r)) && (READ_INDEX((t), (i) * 2 + 1) || READ_INDEX((t), (i) * 2 + 2)))

size_t debug_print_tree(uint8_t *tree, size_t number) {
    size_t last_keyword = 0, index = 0, m_number = 0;
    while (TREE_RANGE_CHECK(tree, number, index)) {
        if (0x01 == READ_INDEX(tree, index * 2 + 1)) {
            last_keyword <<= 0x01;
            index = index * 2 + 1;
        } else {
            last_keyword <<= 0x01;
            last_keyword |= 0x01;
            index = index * 2 + 2;
        } // right.
    }
    for (size_t last_bit = 0x01;;) {
        if (!TREE_RANGE_CHECK(tree, number, index)) {
            std::cout << std::left << std::setw(7) << std::showbase
                      << std::hex << std::uppercase << last_keyword << " ";
            m_number++;
            if (0 == m_number % 10) {
                std::cout << std::endl;
            }
            do {
                index /= 2;
                if (0x01 == (last_keyword & 0x01)) {
                    index -= 1;
                }
                last_bit = last_keyword & 0x01;
                last_keyword >>= 0x01;
            } while (index != 0x00
                     && (last_bit == 0x00 && !READ_INDEX(tree, index * 2 + 2)
                         || last_bit == 0x01));
        }

        if (index == 0x00 && last_bit == 0x00) {
            ;
        } else if (index == 0x00 && last_bit == 0x01) {
            break; // end loop.
        }

        if (last_bit == 0x00 && READ_INDEX(tree, index * 2 + 2)) {
            ;
        } else if (last_bit == 0x01 && READ_INDEX(tree, index * 2 + 1)) {
            last_keyword <<= 0x01;
            index = index * 2 + 1;
            continue;
        } // last bit == 0x00, right first mode. else, left first mode.
        else {
            break; // error
        }

        last_keyword <<= 0x01;
        last_keyword |= 0x01;
        last_bit = 0x01;
        index = index * 2 + 2;
    } // if not all 1 bit on last_keyword, continue it loop.

    std::cout << std::right
              << std::noshowbase
              << std::dec
              << std::nouppercase;
    std::cout << std::endl
              << "                    "
              << "--number of tree's member: "
              << m_number << "--" << std::endl;
    return m_number;
}

template <typename T>
void debug_print_buffer(T *arr, size_t num, const char *str) {
    std::cout << str << std::endl;
    for (size_t i = 0; i < num;) {
        std::cout << " index(" << std::left << std::setw(4) << i << ") ";
        for (size_t j = 0; i < num && j < 10; j++, i++) {
            std::cout << std::left << std::setw(7) << std::showbase
                      << std::hex << std::uppercase << (uint64_t)arr[i] << " ";
        }
        std::cout << std::right
                  << std::noshowbase
                  << std::dec
                  << std::nouppercase
                  << std::endl;
    }
    std::cout << std::endl;
}

#undef TREE_RANGE_CHECK
#undef READ_INDEX

#endif

ZlibDecompress::ZlibDecompress(BitReader &bit_stream) :
    buffer(ZLIB_MAX_WINDOW_LENGTH), current(bit_stream), block_info{} {
    uint16_t zlib_header;
    zlib_header = this->current.read_unumber<uint16_t>();

    // check zlib header bits.
    assert(0x0800 == (zlib_header & 0x0F00) && 0 == (zlib_header & 0x0020));
    // check sum
    assert(0 == (zlib_header % 0x001F));
    this->window_size = ((zlib_header & 0xF000) >> 12);
    this->compress_level = ((zlib_header & 0x00C0) >> 6);

    this->decomp_buffer = (uint8_t *)calloc(ZLIB_MAX_LENGTH, sizeof(uint8_t));
    assert(NULL != this->decomp_buffer);
    this->decompress_block(this->current, this->block_info);

    return;
}

void free_tree(HaffTree &tree) {
    if (NULL != tree.code_table) {
        free(tree.code_table);
    }
    if (NULL != tree.tree) {
        free(tree.tree);
    }
    tree.code_table = NULL, tree.tree = NULL;
    tree.table_size = tree.tree_size = 0;

    return;
}

ZlibDecompress::~ZlibDecompress() {
    free_tree(this->block_info.code_length_tree);
    free_tree(this->block_info.length_tree);
    free_tree(this->block_info.distance_tree);
    free(this->decomp_buffer);

    return;
}

size_t *get_default_code_length_table1() {
    size_t *p_length_table = (size_t *)calloc(288, sizeof(size_t));
    assert(NULL != p_length_table);
    for (size_t i = 0; i < 144; i++) {
        p_length_table[i] = 8;
    }
    for (size_t i = 144; i < 256; i++) {
        p_length_table[i] = 9;
    }
    for (size_t i = 256; i < 280; i++) {
        p_length_table[i] = 7;
    }
    for (size_t i = 280; i < 288; i++) {
        p_length_table[i] = 8;
    }

    return p_length_table;
}

size_t *get_default_code_length_table2() {
    size_t *p_length_table = (size_t *)calloc(30, sizeof(size_t));
    assert(NULL != p_length_table);
    for (size_t i = 0; i < 30; i++) {
        p_length_table[i] = 5;
    }

    return p_length_table;
}

uint8_t ZlibDecompress::decompress_block(BitReader &reader, DeflateBlockInfo &info) {
    info.is_final_block = reader.read_bit();
    info.type = reader.read_bits(2);
    assert(3 > info.type);
    if (info.type == 0) {
        uint16_t len = 0x00;
        reader.read_bytes((uint8_t *)&len, 2); // might BUG
        info.len = len, info.reads = 0x00;
        reader.read_bytes((uint8_t *)&len, 2);
        assert(0x00 == info.len & len);
        return 0;
    } // non compress data. use directly.
    else if (info.type == 1) {
        size_t *tmp_code_length_table = get_default_code_length_table1();
        this->wrapper_create_haff_tree(tmp_code_length_table, info.length_tree, 288);
#ifdef __ZLIB_DECOMPRESS_DEBUG__
        debug_print_tree(info.length_tree.tree, info.length_tree.tree_size);
#endif
        free(tmp_code_length_table);
        tmp_code_length_table = get_default_code_length_table2();
        this->wrapper_create_haff_tree(tmp_code_length_table, info.distance_tree, 30);
#ifdef __ZLIB_DECOMPRESS_DEBUG__
        debug_print_tree(info.distance_tree.tree, info.distance_tree.tree_size);
#endif
        free(tmp_code_length_table);
        this->block_info.code_length_tree.tree = NULL;
        this->block_info.code_length_tree.code_table = NULL;

        return 0;
    } // static haffman compress.

    uint8_t hlit = reader.read_bits(5);
    uint8_t hdist = reader.read_bits(5);
    uint8_t hclen = reader.read_bits(4);

    size_t *p_length_table = (size_t *)calloc(19, sizeof(size_t));
    assert(NULL != p_length_table);
    for (size_t i = 0; i < hclen + 4; i++) {
        uint8_t length = reader.read_bits(3);
        p_length_table[this->H_code_length_table[i]] = length;
    }
    this->wrapper_create_haff_tree(p_length_table, info.code_length_tree, 19);
    free(p_length_table);
#ifdef __ZLIB_DECOMPRESS_DEBUG__
    debug_print_tree(info.code_length_tree.tree, info.code_length_tree.tree_size);
#endif
    p_length_table = this->decompress_tree(reader, info, hlit + 257);
    this->wrapper_create_haff_tree(p_length_table, info.length_tree, hlit + 257);
    free(p_length_table);
#ifdef __ZLIB_DECOMPRESS_DEBUG__
    debug_print_tree(info.length_tree.tree, info.length_tree.tree_size);
#endif
    p_length_table = this->decompress_tree(reader, info, hdist + 1);
    this->wrapper_create_haff_tree(p_length_table, info.distance_tree, hdist + 1);
    free(p_length_table);
#ifdef __ZLIB_DECOMPRESS_DEBUG__
    debug_print_tree(info.distance_tree.tree, info.distance_tree.tree_size);
#endif

    return 0;
}

size_t *ZlibDecompress::decompress_tree(BitReader &reader, DeflateBlockInfo &info, size_t length_table_size) {
    size_t *p_length_table = (size_t *)calloc(length_table_size, sizeof(size_t));
    assert(NULL != p_length_table);
    for (size_t i = 0; i < length_table_size;) {
        size_t read_word = this->decompress_word(reader, info.code_length_tree);
        size_t last_byte = 0, times;
        if (read_word <= 15) {
            p_length_table[i] = read_word;
            i++;
            continue;
        } else if (read_word == 16) {
            last_byte = p_length_table[i - 1];
            times = reader.read_bits(2) + 0x03;
        } else if (read_word == 17) {
            times = reader.read_bits(3) + 0x03;
        } else {
            times = reader.read_bits(7) + 0x0B;
        } // read_word == 18.
        for (size_t j = 0; j < times && i < length_table_size; j++, i++) {
            p_length_table[i] = last_byte;
        }
    }

    return p_length_table;
}

#define READ_INDEX(t, i) (((t)[(i) / 8] >> ((i) % 8)) & 0x01)
#define WRITE_INDEX_TRUE(t, i) ((t)[(i) / 8] |= (0x01 << ((i) % 8)))

size_t ZlibDecompress::decompress_word(BitReader &reader, HaffTree &tree) {
    size_t tree_index = 0, haff_code = 0;
    while (
        tree_index * 2 + 2 < tree.tree_size
        && (READ_INDEX(tree.tree, tree_index * 2 + 1)
            || READ_INDEX(tree.tree, tree_index * 2 + 2))) {
        uint8_t read_bit = reader.read_bit();
        tree_index = tree_index * 2;
        tree_index += (0x00 == read_bit ? 0x01 : 0x02);
        haff_code <<= 1;
        haff_code |= read_bit;
    } // visit tree and get haff code.
    for (size_t j = 0; j < tree.table_size; j++) {
        if (tree.code_table[j] == haff_code) {
            return j;
        }
    } // get origin code.
    return 0;
}

size_t ZlibDecompress::decompress_words(uint8_t *out, size_t max_bytes) {
    size_t read_bytes = 0;
    if (this->block_info.type != 0x00
        || this->current.p_current == this->current.p_end) {
        return 0;
    }
    while (this->current.p_current != this->current.p_end
           && read_bytes < max_bytes) {
        size_t last_bytes = this->block_info.len - this->block_info.reads;
        if (max_bytes > last_bytes + read_bytes) {
            this->current.read_bytes(out + read_bytes, last_bytes);
            read_bytes += last_bytes;
            this->decompress_block(this->current, this->block_info);
            // this->buffer.reset(); // XXX: i think it do not need reset.
            if (0x00 != this->block_info.type) {
                break;
            }
        } else {
            this->current.read_bytes(out + read_bytes, max_bytes - read_bytes);
            read_bytes += max_bytes - read_bytes;
            break;
        }
    }
    this->buffer.write(out, read_bytes);
    return read_bytes;
}

/* NOTE: next_words func and next_block func might stop with :
        1. read to bit-stream ending. (error)
        2. read to bit-stream ending and get turncated word. (error)
        3. read last deflate block last word
        4. read max_bytes data.
*/

size_t ZlibDecompress::next_words(uint8_t *out, size_t max_bytes) {
    size_t read_bytes = 0, writen_bytes = 0;
    read_bytes = writen_bytes = this->decompress_words(out, max_bytes);
    while (this->current.p_current != this->current.p_end
           && read_bytes + ZLIB_MAX_LENGTH <= max_bytes) {
        size_t read_word = this->decompress_word(this->current, this->block_info.length_tree);
        if (this->current.p_current == this->current.p_end && !this->current.read_end) {
            break; // XXX: read truncated data, return.
        }
        if (0x0100 == read_word) {
            if (this->block_info.is_final_block) {
                break; // NOTE: read last block last word, return.
            } else {
                this->decompress_block(this->current, this->block_info);
                read_bytes +=
                    this->decompress_words(out + read_bytes, max_bytes - read_bytes);
            }
        } else if (read_word > 0x0100) {
            size_t extra = 0;
            extra = this->current.read_bits(this->H_length_extra_table[read_word - 0x0101]);
            size_t length = extra + this->H_length_base_table[read_word - 0x0101];
            read_word = this->decompress_word(this->current, this->block_info.distance_tree);
            extra = this->current.read_bits(this->H_distance_extra_table[read_word]);
            size_t distance = extra + this->H_distance_base_table[read_word];
            // NOTE: if this->buffer.buffer_size - this->buffer.free_size < distance, error.
            size_t m_read_bytes =
                this->buffer.read(this->decomp_buffer, 0 - distance, length);
            this->buffer.write(this->decomp_buffer, m_read_bytes);
            read_bytes += m_read_bytes;
            if (distance < length) {
                for (length -= m_read_bytes; 0 != length; length -= m_read_bytes) {
                    assert(length < ZLIB_MAX_LENGTH); // XXX: assert avoid overflow.
                    m_read_bytes =
                        this->buffer.read(this->decomp_buffer, 0 - distance, length);
                    this->buffer.write(this->decomp_buffer, m_read_bytes);
                    read_bytes += m_read_bytes;
                }
            }
        } else {
            this->buffer.write_byte(read_word & 0xFF);
            read_bytes++;
        } // handle read new keyword.
    }
    this->buffer.read(out, 0 - read_bytes, read_bytes);

    return read_bytes;
}

size_t ZlibDecompress::next_block() {
    size_t read_bytes = 0;
    if (0x00 == this->block_info.type) {
        this->current.read_bytes(NULL, this->block_info.len - this->block_info.reads);
        this->decompress_block(this->current, this->block_info);
        this->buffer.reset();
        return this->block_info.len - this->block_info.reads;
    }
    while (this->current.p_end != this->current.p_current) {
        size_t read_word = this->decompress_word(this->current, this->block_info.length_tree);
        if (this->current.p_end == this->current.p_current && !this->current.read_end) {
            break; // XXX: read an ttuncated data.
        } // read an truncated data, ignore it.
        if (0x0100 == read_word) {
            if (this->block_info.is_final_block) {
                break; // NOTE: if read last block last word, return.
            } else {
                this->decompress_block(this->current, this->block_info);
                this->buffer.reset();
                break;
            }
        } else if (read_word > 0x0100) {
            size_t extra = this->current.read_bits(this->H_length_extra_table[read_word - 0x0101]);
            read_bytes += (extra + this->H_length_base_table[read_word - 0x0101]);
            read_word = this->decompress_word(this->current, this->block_info.distance_tree);
            this->current.read_bits(this->H_distance_extra_table[read_word]);
        } else {
            read_bytes++;
        }
    }

    return read_bytes;
}

uint8_t ZlibDecompress::reset() {
    this->current.reset_byte_point();
    free_tree(this->block_info.code_length_tree);
    free_tree(this->block_info.distance_tree);
    free_tree(this->block_info.length_tree);

    this->decompress_block(this->current, this->block_info);
    this->buffer.reset();

    return 0;
}

size_t ZlibDecompress::code_length_table_available_check(size_t *code_length_table, size_t number) {
    for (size_t i = 0; 0 == code_length_table[i];) {
        for (; i < number; i++) {
            if (0 != code_length_table[i]) {
                break;
            }
        }
        assert(0 != code_length_table[i]);
    }

    size_t max_code_length = 0;
    for (size_t i = 0; i < number; i++) {
        if (max_code_length < code_length_table[i]) {
            max_code_length = code_length_table[i];
        }
    }
    size_t sum = 0;
    for (size_t i = 0; i < number; i++) {
        if (0 != code_length_table[i]) {
            sum += (1 << (max_code_length - code_length_table[i]));
        }
    }

    size_t ret = sum > (1 << max_code_length) ? 0 : 1;
#ifdef __ZLIB_DECOMPRESS_DEBUG__
    if (!ret) {
        debug_print_buffer(code_length_table, number, "code_length_table print");
    }
#endif
    return ret;
}

size_t ZlibDecompress::create_haff_tree(size_t *haff_code_table, size_t *code_length_table, uint8_t *(&tree), size_t number) {
    size_t tree_size = 10;
    uint8_t *ret = (uint8_t *)calloc(tree_size, sizeof(uint8_t));
    assert(NULL != ret);
    assert(this->code_length_table_available_check(code_length_table, number));

    for (size_t i = 0; i < number; i++) {
        if (0 == code_length_table[i]) {
            continue;
        }
        size_t max_size = (0x0001 << (code_length_table[i] + 1)) - 1;
        if (0 != max_size % 8) {
            max_size += (8 - (max_size % 8));
        } // round to 8 edge.
        max_size >>= 3;
        if (max_size > tree_size) {
            uint8_t *tmp = (uint8_t *)realloc(ret, max_size);
            assert(NULL != tmp);
            ret = tmp;

            memset(ret + tree_size, 0, max_size - tree_size);
            tree_size = max_size;
        }

        for (size_t j = code_length_table[i] - 1, last_index = 0; j < code_length_table[i]; j--) {
            last_index *= 2;
            if (0x00 == (haff_code_table[i] & (0x01 << j))) {
                last_index += 1;
            } else {
                last_index += 2;
            } // goto right.
            WRITE_INDEX_TRUE(ret, last_index);
        }
    }

    tree = ret;
    return tree_size << 3;
}

#undef READ_INDEX
#undef WRITE_INDEX_TRUE

// min must not eqal max, returns an number in (min, max]
template <typename T>
T get_range_minium(T *arr, T min, T max, size_t size) {
    T ret = max;

    for (size_t i = 0; i < size; i++) {
        if (arr[i] > min && arr[i] < ret) {
            ret = arr[i];
        }
    }

    return ret;
}

void ZlibDecompress::create_haff_code_table(size_t *code_length_table, size_t *ret, size_t number) {
    size_t *table_index = (size_t *)calloc(number, sizeof(size_t));
    size_t *temp_buffer = (size_t *)calloc(number, sizeof(size_t));
    assert(NULL != table_index && NULL != temp_buffer);
    assert(this->code_length_table_available_check(code_length_table, number));

    size_t minium = code_length_table[0];
    size_t maxium = minium;
    for (size_t i = 0; i < number; i++) {
        if (code_length_table[i] < minium) {
            minium = code_length_table[i];
        } else if (code_length_table[i] > maxium) {
            maxium = code_length_table[i];
        }
    }
    for (size_t i = 0; i < number;) {
        for (size_t j = 0; j < number; j++) {
            if (code_length_table[j] == minium) {
                temp_buffer[i] = minium;
                table_index[i] = j;
                i++;
            }
        }
        minium = get_range_minium(code_length_table, minium, maxium, number);
    }

    size_t index = 0;
    for (; index < number; index++) {
        if (0 != temp_buffer[index]) {
            break;
        }
        ret[index] = -1;
    }
    index += 1;
    for (; index < number; index++) {
        if (temp_buffer[index] != temp_buffer[index - 1]) {
            ret[index] =
                (ret[index - 1] + 1) << (temp_buffer[index] - temp_buffer[index - 1]);
        } else {
            ret[index] = ret[index - 1] + 1;
        }
    }
    memcpy(temp_buffer, ret, sizeof(size_t) * number);
    for (size_t i = 0; i < number; i++) {
        ret[table_index[i]] = temp_buffer[i];
    }

    free(temp_buffer);
    free(table_index);
    return;
}

void ZlibDecompress::wrapper_create_haff_tree(size_t *code_length_table, HaffTree &tree, size_t number) {
    size_t *p_code_table = (size_t *)calloc(number, sizeof(size_t));
    assert(NULL != p_code_table);
    assert(this->code_length_table_available_check(code_length_table, number));

    uint8_t *m_tree = NULL;
    this->create_haff_code_table(code_length_table, p_code_table, number);
    free_tree(tree); // free origin tree.
    size_t tree_size = this->create_haff_tree(p_code_table, code_length_table, m_tree, number);
    tree = {m_tree, tree_size, p_code_table, number};

    return;
}