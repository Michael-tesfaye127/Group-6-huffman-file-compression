// crc32.cpp - CRC-32 (IEEE) used to verify compressed and restored files.

#include "huffman/crc32.hpp"

#include <array>

namespace huffman {

namespace {

std::array<std::uint32_t, 256> makeTable() noexcept {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1U) ? (0xEDB88320U ^ (c >> 1U)) : (c >> 1U);
        }
        table[i] = c;
    }
    return table;
}

}  // namespace

std::uint32_t crc32Update(std::uint32_t currentCrc,
                          const std::uint8_t* data,
                          std::size_t length) noexcept {
    static const std::array<std::uint32_t, 256> table = makeTable();
    std::uint32_t crc = currentCrc ^ 0xFFFFFFFFU;
    for (std::size_t i = 0; i < length; ++i) {
        crc = table[(crc ^ data[i]) & 0xFFU] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFU;
}

std::uint32_t crc32(const std::uint8_t* data, std::size_t length) noexcept {
    return crc32Update(0U, data, length);
}

}  // namespace huffman
