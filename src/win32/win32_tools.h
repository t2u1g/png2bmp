#ifndef __WIN32_TOOLS_H__
#define __WIN32_TOOLS_H__
#include <stdint.h>
#include <stdio.h>

#include <iostream>
#include <cassert>

#include <Windows.h>
#include <process.h>

class FileStringHandle {
private:
public:
    HANDLE file_handle = (void *)-1;
    char *c_data = NULL;
    uint64_t file_size = 0ULL;

    FileStringHandle(const char *file_path);
    ~FileStringHandle();
};

class FileMapViewHandle {
private:
public:
    HANDLE file_handle = (void *)-1;
    HANDLE file_mapping_handle = (void *)0;
    void *v_data = NULL;
    uint64_t memory_size = 0ULL;
    uint64_t file_size = 0ULL;

    FileMapViewHandle(const char *file_path, bool craete_file_map_view = true);
    ~FileMapViewHandle();
};

typedef struct WindowClassData {
    char *window_class_name;
    ATOM window_class_atom;
} WindowCalssData;

typedef struct WindowInstanceData {
    char *window_name;
    int width, heigh;
    int bitmap_width, bitmap_heigh;
    int window_class_list_index;
    HWND window_handle;
} WindowInstanceData;

// XXX: it's so bad implementation. who can improved it???
// class NamedWindowHandle {
// private:
//     // static MSG msg;

//     static long long __stdcall WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam,
//                                           LPARAM lParam);
//     static unsigned __stdcall message_thraed_proc(void *args);
//     static uint32_t
//     message_thread_create_window(NamedWindowHandle *arg1,
//                                  WindowInstanceData *p_window_inst_data);

// public:
//     static const int max_number = 10;
//     static int window_class_number;
//     static int window_instance_number;
//     static HANDLE message_thread_handle;
//     static uint32_t message_thread_id;
//     static uint32_t main_thread_id;

//     static WindowCalssData window_class_list[max_number];
//     static WindowInstanceData *p_window_inst_data_list[max_number];

//     int window_class_id;

//     NamedWindowHandle();
//     ~NamedWindowHandle();

//     uint32_t register_window_class(const char *window_class_name);
//     uint32_t create_window(const char *window_name, int width, int heigh, int bit_width, int bit_heigh);
//     virtual long long WindowProcImplement(HWND hwnd, UINT uMsg, WPARAM wParam,
//                                           LPARAM lParam);
// };

// typedef struct MessageThreadParam {
//     NamedWindowHandle *p_this;
//     WindowInstanceData *p_window_inst_data;
// } MessageThreadParam;

class BitMapHandle {
private:
    HGDIOBJ dc_default_obj_handle = NULL;
    FileMapViewHandle *p_file_map_view = nullptr;

public:
    int width = 0, heigh = 0;
    int bit_count = 0, color_number = 0;
    uint8_t *ps_data = NULL;
    BITMAPINFO* p_bitmapinfo = NULL;
    HDC dc_handle = NULL;
    HBITMAP bitmap_handle = NULL;
    
    BitMapHandle(int m_width, int m_heigh, int bit_count,
                 RGBQUAD *color_table = NULL, int color_number = 0,
                 const char *bitmap_file_path = NULL);
    ~BitMapHandle();

    bool save_bitmap(const char* file_path);
};

class VirtualMemoryHandle {
private:
public:
    HANDLE h_process = NULL;
    void* p_data = NULL;
    size_t memory_size = 0;

    VirtualMemoryHandle(size_t size, HANDLE process = NULL);
    VirtualMemoryHandle(VirtualMemoryHandle&& rhs) = delete;
    ~VirtualMemoryHandle();

    bool save(const char* file_path);
};

class win32Gui {
private:
    static long long __stdcall WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    static unsigned __stdcall message_thraed_proc(void *args);
    static uint32_t message_create_window(win32Gui *p_this);

    virtual long long WindowProcImplement(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

public:
    static char *window_class_name;
    static ATOM window_class_atom;
    static HANDLE msg_thread_handle;
    static uint32_t msg_thread_id;

    char *window_name = NULL;
    HWND hwnd = NULL;
    long width = 0, heigh = 0;
    uint32_t start_thread_id = 0;

    ~win32Gui();
    win32Gui(const char *name, long m_width, long m_heigh);
    win32Gui(win32Gui &&rhs);
    win32Gui &operator=(win32Gui &&rhs);

    // BUG: use it will get HeapErrorAssert. do not use it.
    static win32Gui create(const char *name, long m_width, long m_heigh);
    uint32_t thread_create_window();
};

#endif