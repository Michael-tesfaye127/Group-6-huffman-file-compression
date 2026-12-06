#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace huffman {

/**
 * @brief Incrementally updates an IEEE 802.3 CRC-32 checksum.
 * @param currentCrc Initialized to 0 for the first chunk, or the previous crc32Update() result.
 */
std::uint32_t crc32Update(std::uint32_t currentCrc,
                          const std::uint8_t* data,
                          std::size_t length) noexcept;

/**
 * @brief Computes the IEEE 802.3 CRC-32 checksum (polynomial 0xEDB88320).
 */
std::uint32_t crc32(const std::uint8_t* data, std::size_t length) noexcept;

inline std::uint32_t crc32(const std::vector<std::uint8_t>& data) noexcept {
    return crc32(data.data(), data.size());
}

}  // namespace huffman
