# toolchain-mingw.cmake — 强制使用 MinGW GCC
#
# 用法: cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw.cmake

set(CMAKE_C_COMPILER   gcc   CACHE STRING "C compiler")
set(CMAKE_CXX_COMPILER g++   CACHE STRING "C++ compiler")
