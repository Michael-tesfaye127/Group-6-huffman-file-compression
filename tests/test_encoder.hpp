// test_encoder.hpp
// Helper encoder for decompression tests using the unified Group 6 engine.

#ifndef TEST_ENCODER_HPP
#define TEST_ENCODER_HPP

#include "huffman/compressor.hpp"
#include "huffman/crc32.hpp"
#include "huffman/file_format.hpp"
#include "huffman/huffman_tree.hpp"

#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace testenc {

inline std::vector<std::uint8_t> encode(const std::vector<std::uint8_t>& data) {
    std::array<std::uint64_t, 256> freqs{};
    for (std::uint8_t b : data) {
        ++freqs[b];
    }

    const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqs);
    const std::string raw(reinterpret_cast<const char*>(data.data()), data.size());
    std::istringstream in(raw, std::ios::binary);
    std::ostringstream out(std::ios::binary);
    huffman::Compressor::compressStream(in, out, freqs, tree.root());

    const std::string encoded = out.str();
    return std::vector<std::uint8_t>(encoded.begin(), encoded.end());
}

}  // namespace testenc

#endif  // TEST_ENCODER_HPP
