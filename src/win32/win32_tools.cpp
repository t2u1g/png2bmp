#include "win32_tools.h"

FileStringHandle::FileStringHandle(const char *file_path) {
    this->file_handle = CreateFileA(file_path, GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (INVALID_HANDLE_VALUE == this->file_handle) {
        return;
    } // can not open file

    LARGE_INTEGER largeInteger;
    memset(&largeInteger, 0, sizeof(LARGE_INTEGER));
    GetFileSizeEx(this->file_handle, &largeInteger);
    this->file_size = largeInteger.QuadPart;

    this->c_data = (char *)malloc(this->file_size + 1);
    assert(NULL != this->c_data);
    memset(this->c_data, 0, this->file_size + 1);
    DWORD read_bytes = 0;
    BOOL ret = ReadFile(this->file_handle, this->c_data, this->file_size, &read_bytes, NULL);
    assert(false != ret);

    return;
}

FileStringHandle::~FileStringHandle() {
    if (INVALID_HANDLE_VALUE != this->file_handle) {
        CloseHandle(this->file_handle);
    }
    if (NULL != this->c_data) {
        free(this->c_data);
    }

    return;
}

FileMapViewHandle::FileMapViewHandle(const char *file_path,
                                     bool create_file_map_view) {
    this->file_handle = CreateFileA(file_path, GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    assert(INVALID_HANDLE_VALUE != this->file_handle);
    this->file_mapping_handle =
        CreateFileMappingA(this->file_handle, NULL, PAGE_READWRITE, 0, 0,
                           NULL // file_mapping object is non-name
        );
    assert(NULL != this->file_mapping_handle);
    if (false == create_file_map_view) {
        return;
    }
    this->v_data = MapViewOfFile(this->file_mapping_handle,
                                 FILE_MAP_WRITE | FILE_MAP_COPY, 0, 0,
                                 0 // mapping to file end
    );
    assert(NULL != this->v_data);

    LARGE_INTEGER largeInteger;
    memset(&largeInteger, 0, sizeof(LARGE_INTEGER));
    GetFileSizeEx(this->file_handle, &largeInteger);
    this->file_size = largeInteger.QuadPart;

    MEMORY_BASIC_INFORMATION memoryInfo = {0};
    VirtualQuery(this->v_data, &memoryInfo, sizeof(MEMORY_BASIC_INFORMATION));
    this->memory_size = memoryInfo.RegionSize;

    return;
}

FileMapViewHandle::~FileMapViewHandle() {
    if (NULL != this->v_data) {
        UnmapViewOfFile(this->v_data);
    }
    if (NULL != this->file_mapping_handle) {
        CloseHandle(this->file_mapping_handle);
    }
    if (INVALID_HANDLE_VALUE != this->file_handle) {
        CloseHandle(this->file_handle);
    }

    return;
}

BitMapHandle::BitMapHandle(int m_width, int m_heigh, int m_bit_count,
                           RGBQUAD *color_table, int m_color_number, const char *bitmap_file_path) :
    width(m_width), heigh(m_heigh), bit_count(m_bit_count), color_number(m_color_number) {
    BITMAPINFO *p_bi = NULL;
    if (0 != m_color_number) {
        p_bi = (BITMAPINFO *)malloc(sizeof(BITMAPINFO) + (m_color_number - 1) * sizeof(RGBQUAD));
        memset(p_bi, 0, sizeof(BITMAPINFO) + (m_color_number - 1) * sizeof(RGBQUAD));
        memcpy(&p_bi->bmiColors, color_table, sizeof(RGBQUAD) * m_color_number);
    } else {
        p_bi = (BITMAPINFO *)malloc(sizeof(BITMAPINFO));
        memset(p_bi, 0, sizeof(BITMAPINFO));
    }
    p_bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    p_bi->bmiHeader.biWidth = width;
    p_bi->bmiHeader.biHeight = -heigh;
    p_bi->bmiHeader.biPlanes = 1;
    p_bi->bmiHeader.biBitCount = m_bit_count;
    p_bi->bmiHeader.biCompression = BI_RGB;
    p_bi->bmiHeader.biClrUsed = m_color_number;

    HANDLE file_mapping_handle = NULL;
    if (NULL != bitmap_file_path) {
        this->p_file_map_view = new FileMapViewHandle(bitmap_file_path, false);
        file_mapping_handle = this->p_file_map_view->file_mapping_handle;
    }
    void *pBitMapBuffer = NULL;
    this->dc_handle = CreateCompatibleDC(NULL);
    assert(NULL != this->dc_handle);
    this->bitmap_handle =
        CreateDIBSection(this->dc_handle, p_bi, DIB_RGB_COLORS, &pBitMapBuffer,
                         file_mapping_handle, 0);
    if (NULL == this->bitmap_handle) {
        printf("CreateDIBSection failed with: %lu\n", GetLastError());
        assert(NULL != this->bitmap_handle);
    }
    this->dc_default_obj_handle = SelectObject(
        this->dc_handle,
        this->bitmap_handle); // XXX: here, if other BitMapHandle Instance Create,
                              // it will change Object selected in current DC
    this->ps_data = (uint8_t *)pBitMapBuffer;

    // free(p_bi); // XXX: changed.
    this->p_bitmapinfo = p_bi;
    return;
}

BitMapHandle::~BitMapHandle() {
    if (NULL != this->dc_default_obj_handle) {
        SelectObject(this->dc_handle, this->dc_default_obj_handle);
    }
    if (NULL != this->bitmap_handle) {
        DeleteObject(this->bitmap_handle);
    }
    if (NULL != this->dc_handle) {
        DeleteDC(this->dc_handle);
    }
    if (nullptr != this->p_file_map_view) {
        this->p_file_map_view->~FileMapViewHandle();
    }
    if (NULL != this->p_bitmapinfo) {
        free(this->p_bitmapinfo);
    }

    return;
}

bool BitMapHandle::save_bitmap(const char *file_path) {
    size_t origin_stride = ((this->width * this->bit_count) + 7 & ~7) >> 3;
    size_t stride = (origin_stride + 3) & ~3;

    BITMAPFILEHEADER bmf_header;
    memset(&bmf_header, 0, sizeof(BITMAPFILEHEADER));

    bmf_header.bfType = 0x4D42;
    bmf_header.bfOffBits =
        sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)
        + this->color_number * sizeof(RGBQUAD);
    bmf_header.bfSize = bmf_header.bfOffBits + this->heigh * stride;

    HANDLE file_handle = CreateFileA(file_path, GENERIC_READ | GENERIC_WRITE,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                     CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (INVALID_HANDLE_VALUE == file_handle) {
        return false;
    } // can not open file

    DWORD write_bytes = 0;
    bool ret = WriteFile(file_handle, &bmf_header,
                         sizeof(BITMAPFILEHEADER),
                         &write_bytes, NULL);
    if (true == ret) {
        ret = WriteFile(file_handle, &this->p_bitmapinfo->bmiHeader,
                        sizeof(BITMAPINFOHEADER),
                        &write_bytes, NULL);
        if (true == ret) {
            ret = WriteFile(file_handle, &this->p_bitmapinfo->bmiColors,
                            sizeof(RGBQUAD) * this->color_number,
                            &write_bytes, NULL);
            if (true == ret) {
                ret = WriteFile(file_handle, this->ps_data,
                                this->heigh * stride,
                                &write_bytes, NULL);
            }
        }
    }

    CloseHandle(file_handle);
    return ret;
}

VirtualMemoryHandle::VirtualMemoryHandle(size_t size, HANDLE process) {
    if (NULL == process) {
        process = GetCurrentProcess();
    }
    assert(NULL != process);

    void *p_mem = VirtualAllocEx(process, NULL, size,
                                 MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    assert(NULL != p_mem);
    this->p_data = p_mem;
    this->memory_size = size;
    this->h_process = process;

    return;
}

VirtualMemoryHandle::~VirtualMemoryHandle() {
    bool ret = VirtualFreeEx(this->h_process, this->p_data, 0, MEM_RELEASE);
    assert(0 != ret);

    return;
}

bool VirtualMemoryHandle::save(const char *file_path)
{
    HANDLE file_handle = CreateFileA(file_path, GENERIC_READ | GENERIC_WRITE,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                     CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (INVALID_HANDLE_VALUE == file_handle) {
        return false;
    } // can not open file

    DWORD write_bytes = 0;
    bool ret = WriteFile(file_handle, this->p_data, this->memory_size, &write_bytes, NULL);
    
    CloseHandle(file_handle);
    return ret;
}

char *win32Gui::window_class_name = NULL;
ATOM win32Gui::window_class_atom = NULL;
HANDLE win32Gui::msg_thread_handle = NULL;
uint32_t win32Gui::msg_thread_id = 0;

char *random_string(size_t len) {
    char *ret = (char *)calloc(len + 1, sizeof(char));
    assert(NULL != ret);

    srand(time(NULL));
    for (size_t i = 0; i < len; i++) {
        ret[i] = (rand() % 64) + 0x21;
    }
    return ret;
}

long long __stdcall win32Gui::WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    win32Gui *p_this = (win32Gui *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
    if (nullptr == p_this) {
        return DefWindowProcA(hwnd, uMsg, wParam, lParam);
    }

    return p_this->WindowProcImplement(hwnd, uMsg, wParam, lParam);
}

unsigned __stdcall win32Gui::message_thraed_proc(void *args) {
    win32Gui *p_this = (win32Gui *)args;
    bool ret = false;

    win32Gui::message_create_window(p_this);
    ret = PostThreadMessageA(p_this->start_thread_id, WM_USER + 2, NULL, NULL);
    assert(true == ret);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0)) {
        if (msg.hwnd == NULL && msg.message == WM_USER + 1) {
            p_this = (win32Gui *)msg.wParam;

            win32Gui::message_create_window(p_this);
            ret = PostThreadMessageA(p_this->start_thread_id, WM_USER + 2, NULL, NULL);
            assert(true == ret);
            continue;
        }

        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (ret ? 0 : 1);
}

uint32_t win32Gui::message_create_window(win32Gui *p_this) {
    HINSTANCE hInstance = GetModuleHandleA(NULL);
    RECT rect = {350, 200,
                 350 + p_this->width,
                 200 + p_this->heigh};
    AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, false, WS_EX_OVERLAPPEDWINDOW);

    HWND hWnd = CreateWindowExA(
        WS_EX_OVERLAPPEDWINDOW,
        win32Gui::window_class_name, p_this->window_name,
        WS_OVERLAPPEDWINDOW,
        rect.left, rect.top,
        rect.right - rect.left, rect.bottom - rect.top,
        NULL, NULL, hInstance, NULL);
    assert(NULL != hWnd);
    p_this->hwnd = hWnd;

    SetWindowLongPtrA(hWnd, GWLP_USERDATA, (LONG_PTR)p_this);
    ShowWindow(hWnd, 1);
    UpdateWindow(hWnd);

    return 0;
}

long long win32Gui::WindowProcImplement(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }

    return DefWindowProcA(hwnd, uMsg, wParam, lParam);
}

win32Gui::~win32Gui() {
    if (NULL != this->hwnd) {
        free(this->window_name);
        if (0 != win32Gui::msg_thread_id) {
            PostThreadMessageA(win32Gui::msg_thread_id, WM_CLOSE, 0, 0);
            WaitForSingleObject(win32Gui::msg_thread_handle, INFINITE);
            win32Gui::msg_thread_id = 0;
            win32Gui::msg_thread_handle = NULL;

            // NOTE: i dont know how to destory window class.
            free(win32Gui::window_class_name);
            win32Gui::window_class_name = NULL;
            win32Gui::window_class_atom = NULL;
        }
    }
}

win32Gui::win32Gui(const char *name, long m_width, long m_heigh) :
    width(m_width), heigh(m_heigh) {
    if (NULL == win32Gui::window_class_name) {
        win32Gui::window_class_name = random_string(10);

        WNDCLASSEX wcex;
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.style = CS_HREDRAW | CS_VREDRAW;
        wcex.lpfnWndProc = win32Gui::WindowProc;
        wcex.cbClsExtra = 0;
        wcex.cbWndExtra = 0;
        wcex.hInstance = GetModuleHandleA(NULL);
        wcex.hIcon = LoadIcon(wcex.hInstance, IDI_APPLICATION);
        wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
        wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wcex.lpszMenuName = NULL;
        wcex.lpszClassName = win32Gui::window_class_name;
        wcex.hIconSm = LoadIcon(wcex.hInstance, IDI_APPLICATION);

        win32Gui::window_class_atom = RegisterClassExA(&wcex);
    }

    this->start_thread_id = GetCurrentThreadId();
    size_t len = strlen(name);
    char *m_window_name = (char *)calloc(len + 1, sizeof(char));
    assert(NULL != m_window_name);
    strncpy(m_window_name, name, len);
    this->window_name = m_window_name;

    return;
}

win32Gui::win32Gui(win32Gui &&rhs) {
    *this = std::move(rhs);
    return;
}

win32Gui &win32Gui::operator=(win32Gui &&rhs) {
    this->window_name = rhs.window_name;
    this->hwnd = rhs.hwnd;
    this->width = rhs.width, this->heigh = rhs.heigh;
    this->start_thread_id = rhs.start_thread_id;

    rhs.window_name = NULL;
    rhs.hwnd = NULL;
    return *this;
}

win32Gui win32Gui::create(const char *name, long m_width, long m_heigh) {
    abort();
    win32Gui ret(name, m_width, m_heigh);
    ret.thread_create_window();
    return ret;
}

uint32_t win32Gui::thread_create_window() {
    if (0 == win32Gui::msg_thread_id) {
        HANDLE thread_handle = 0;
        thread_handle =
            (HANDLE)_beginthreadex(NULL, 0, win32Gui::message_thraed_proc,
                                   this, 0, &win32Gui::msg_thread_id);
        assert(0 != thread_handle);
        win32Gui::msg_thread_handle = thread_handle;

        Sleep(200);
    } // create message-loop thread.
    else {
        bool ret = false;
        ret = PostThreadMessageA(win32Gui::msg_thread_id, WM_USER + 1,
                                 (WPARAM)this, (LPARAM)NULL);
        assert(true == ret);
    }

    MSG msg;
    while (true) {
        if (PeekMessageA(&msg, NULL, WM_USER + 2, WM_USER + 2, PM_REMOVE)) {
            break;
        }
        Sleep(1);
    } // get response.
    return 0;
}