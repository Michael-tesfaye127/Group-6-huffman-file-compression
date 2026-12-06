cmake_minimum_required(VERSION 3.10)
project(HuffmanDecompression CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(huffman_decompression
    src/decompressor.cpp
    src/verifier.cpp
    src/crc32.cpp)
target_include_directories(huffman_decompression PUBLIC include)
if(MSVC)
    target_compile_options(huffman_decompression PRIVATE /W4)
else()
    target_compile_options(huffman_decompression PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(huffman_decompress src/main_decompress.cpp)
target_link_libraries(huffman_decompress PRIVATE huffman_decompression)

enable_testing()
add_executable(test_decompression tests/test_decompression.cpp)
target_include_directories(test_decompression PRIVATE tests)
target_link_libraries(test_decompression PRIVATE huffman_decompression)
add_test(NAME decompression_tests COMMAND test_decompression)
