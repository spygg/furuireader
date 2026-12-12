# FuruiReader - 根入口（薄转发到 src/）
# 主工程在 src/，本文件只为让 IDE / cmake -S . -B build 直接可用。
cmake_minimum_required(VERSION 3.16)

# MinGW Makefiles 生成器需要在读工程前确定 make 程序；只给 CMAKE_C_COMPILER
# 却没把 Qt Tools/mingw*/bin 加进 PATH 时会报 CMAKE_MAKE_PROGRAM is not set。
# 从编译器同目录自动找 mingw32-make，与福瑞音乐保持同样的命令行体验。
if(WIN32 AND CMAKE_GENERATOR STREQUAL "MinGW Makefiles" AND NOT CMAKE_MAKE_PROGRAM)
    get_filename_component(_reader_cc_dir "${CMAKE_C_COMPILER}" DIRECTORY)
    if(EXISTS "${_reader_cc_dir}/mingw32-make.exe")
        set(CMAKE_MAKE_PROGRAM "${_reader_cc_dir}/mingw32-make.exe"
            CACHE FILEPATH "MinGW Makefiles 的 make 程序" FORCE)
    endif()
endif()

project(FuruiReaderRoot LANGUAGES CXX)
add_subdirectory(src)
if(FURUI_BUILD_TESTS)
    enable_testing()
endif()
