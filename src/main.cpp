#include <iostream>

#include "win32/win32_tools.h"
#include "tools/bit_reader.h"
#include "png_reader.h"
#include "zlib_decompress.h"

class BitMapGui : public win32Gui {
private:
public:
    int bmp_width = 0, bmp_heigh = 0;
    HDC hDc = NULL;

    BitMapGui(const char *name, int wnd_width, int wnd_heigh, int bmp_width, int bmp_heigh) :
        win32Gui(name, wnd_width, wnd_heigh), bmp_width(bmp_width), bmp_heigh(bmp_heigh) {
        ;
    }

    void flush_gui() {
        InvalidateRect(this->hwnd, nullptr, TRUE);
        GdiFlush();
    }

    long long WindowProcImplement(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) override {
        switch (uMsg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);

            if (NULL != this->hDc) {
                StretchBlt(hdc, 0, 0,
                           this->width, this->heigh,
                           this->hDc, 0, 0,
                           this->bmp_width, this->bmp_heigh,
                           SRCCOPY);
            }

            EndPaint(hwnd, &ps);
        } break;
        case WM_SIZE: {
            int clientWidth = LOWORD(lParam);
            int clientHeight = HIWORD(lParam);

            if (NULL != this->hDc) {
                this->width = clientWidth, this->heigh = clientHeight;
            }

            InvalidateRect(hwnd, nullptr, TRUE);
        } break;
        default:
            break;
        }
        return DefWindowProcA(hwnd, uMsg, wParam, lParam);
    }
};

const int window_width = 400, window_heigh = 400;

void pixel_converse(uint8_t *origin, uint8_t *res) {
    uint32_t tmp = ((origin[0] << 8) | origin[1]);
    tmp = (tmp + 128) >> 8;
    res[0] = tmp & 0xFF;
    return;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        return 0;
    }

    FileMapViewHandle h_file(argv[1]);
    PngReader h_png_reader((uint8_t *)h_file.v_data, h_file.file_size);
    BitReader h_bit_stream(h_png_reader.p_block_queue);
    ZlibDecompress h_zlib_decompress(h_bit_stream);

    std::cout << "members of block inner queue: " << h_png_reader.p_block_queue->size() << std::endl;
    size_t line_bytes = (((h_png_reader.bit_count * h_png_reader.width) + 7 & ~7) >> 3) + 3 & ~3;
    size_t predict_size = (line_bytes + 1) * (h_png_reader.heigh + 1);
    predict_size = predict_size + 4095 & ~4095;

    size_t count = 0, read = 0;
    VirtualMemoryHandle h_pixelmemory(predict_size), h_picturememory(predict_size);
    uint8_t *p_data = (uint8_t *)h_pixelmemory.p_data;
    count = 0, read = h_zlib_decompress.next_words(p_data, 4096);
    count += read;
    while (0 != read && count < h_pixelmemory.memory_size) {
        read = h_zlib_decompress.next_words(p_data + count, 4096);
        count += read;
    }
    assert(predict_size >= count);
    h_png_reader.defilter_png_origin_data(p_data, (uint8_t *)h_picturememory.p_data);

    std::cout << "total data bytes: " << count << std::endl;
    std::cout << "decompress status: "
              << (h_png_reader.p_block_queue->size() == 0ULL ? "success" : "fail") << std::endl;

    size_t color_table_size = 0;
    RGBQUAD *p_color_table = NULL;
    if (0 == h_png_reader.type) {
        color_table_size = 256;
        p_color_table = (RGBQUAD *)calloc(color_table_size, sizeof(RGBQUAD));
        assert(NULL != p_color_table);
        for (size_t i = 0; i < 256; i++) {
            p_color_table[i] = {(uint8_t)i, (uint8_t)i, (uint8_t)i, (uint8_t)0};
        }
    }

    size_t bitmap_bit_count = h_png_reader.bit_count == 48 ? 24 : h_png_reader.bit_count;
    BitMapHandle bit_handle(h_png_reader.width, h_png_reader.heigh, bitmap_bit_count,
                            p_color_table, color_table_size, NULL);
    if (h_png_reader.type == 0) {
        memcpy(bit_handle.ps_data, h_picturememory.p_data, line_bytes * h_png_reader.heigh);
    } else {
        size_t m_line_bytes = (h_png_reader.width * 3) + 3 & ~3;

        for (size_t i = 0; i < h_png_reader.heigh; i++) {
            for (size_t j = 0; j < h_png_reader.width; j++) {
                uint8_t *ps_data = bit_handle.ps_data + i * m_line_bytes + j * 3;
                if (bitmap_bit_count != h_png_reader.bit_count) {
                    uint8_t *m_p_data = ((uint8_t *)h_picturememory.p_data) + i * line_bytes + j * sizeof(uint16_t) * 3;
                    pixel_converse(&m_p_data[4], &ps_data[0]);
                    pixel_converse(&m_p_data[2], &ps_data[1]);
                    pixel_converse(&m_p_data[0], &ps_data[2]);
                } else {
                    uint8_t *m_p_data = ((uint8_t *)h_picturememory.p_data) + i * line_bytes + j * 3;
                    ps_data[0] = m_p_data[2], ps_data[1] = m_p_data[1], ps_data[2] = m_p_data[0];
                }
            }
        }
    }

    if (argc == 3) {
        bool ret = bit_handle.save_bitmap(argv[2]);
        std::cout << "png width: " << h_png_reader.width << " png heigh: " << h_png_reader.heigh << std::endl;
        std::cout << "png file type: " << (uint64_t)h_png_reader.type << std::endl;
        std::cout << "bit_count of png: " << (uint64_t)h_png_reader.bit_count << std::endl;
        std::cout << "result save status: " << (ret ? "success" : "fail") << std::endl;
    } else if (argc == 2) {
        BitMapGui bit_test1("png2bmp window", window_width, window_heigh, 
                            bit_handle.width, bit_handle.heigh);

        bit_test1.hDc = bit_handle.dc_handle;
        bit_test1.thread_create_window();
        bit_test1.flush_gui();
        WaitForSingleObject(bit_test1.msg_thread_handle, INFINITE);
    }

    return 0;
}