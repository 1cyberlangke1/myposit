cmake_minimum_required(VERSION 3.28)

# ============================================================================
# Project
# ============================================================================
project(myposit
  VERSION 0.1.0
  DESCRIPTION "C++23 Posit (Unum Type III) header-only library"
  LANGUAGES CXX
)

# ============================================================================
# C++ Standard — C++23
# ============================================================================
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ============================================================================
# Compiler Options
# ============================================================================
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(
    -Wall -Wextra -Wpedantic        # 所有标准警告
    -Wconversion                    # 隐式转换警告
    -Wsign-conversion               # 符号转换警告
    -Wnull-dereference              # 空指针解引用
    -Wformat=2                      # 格式字符串安全
    -Wshadow                        # 变量遮蔽
    -Werror                         # 警告即错误
  )

  if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR NOT CMAKE_BUILD_TYPE)
    add_compile_options(-g -Og)
  else()
    add_compile_options(-O2 -DNDEBUG)
  endif()
endif()

# ============================================================================
# Sources
# ============================================================================
set(SOURCES
  src/main.cpp
)

set(HEADERS
  include/myposit.hpp
)

# ============================================================================
# Header-only library target
# ============================================================================
add_library(${PROJECT_NAME}_hdr INTERFACE)
target_include_directories(${PROJECT_NAME}_hdr
  INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
add_library(${PROJECT_NAME}::myposit ALIAS ${PROJECT_NAME}_hdr)

# ============================================================================
# Demo executable
# ============================================================================
add_executable(${PROJECT_NAME}
  ${SOURCES}
)

target_include_directories(${PROJECT_NAME}
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(${PROJECT_NAME}
  PRIVATE
    ${PROJECT_NAME}_hdr
)

# ============================================================================
# Tests
# ============================================================================
enable_testing()

add_subdirectory(tests)
