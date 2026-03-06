cmake_minimum_required(VERSION 3.16)
project(png2bmp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(png2bmp)

target_sources(png2bmp 
    PRIVATE
        src/tools/bit_reader.cpp
        src/tools/ring_buffer.cpp
        src/win32/win32_tools.cpp
        src/png_reader.cpp
        src/zlib_decompress.cpp
        src/main.cpp
)# add private file to target png2bmp.