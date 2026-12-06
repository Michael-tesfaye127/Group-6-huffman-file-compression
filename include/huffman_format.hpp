// huffman_format.hpp
// Shared definition of the compressed file format (.huf), version 1.
//
// PROPOSED BY: Tsion Birhanu (Member 6) for agreement with
//              Mubarek Muhammed (Member 5, compression).
// Both the compressor and the decompressor MUST follow this layout exactly.
//
// All multi-byte integers are stored LITTLE-ENDIAN.
//
//  Offset  Size        Field
//  ------  ----------  ---------------------------------------------------
//  0       4           magic            = 'H' 'U' 'F' 'F'
//  4       1           version          = 1
//  5       1           reserved         = 0
//  6       2           symbol_count     number of distinct bytes (0..256)
//  8       8           original_size    size of the original file in bytes
//  16      8           encoded_bits     number of meaningful payload bits
//  24      4           crc32            CRC-32 (IEEE) of the original file
//  28      9 * N       frequency table, N = symbol_count entries of:
//                         1 byte  symbol      (strictly ascending order)
//                         8 bytes frequency   (> 0)
//  28+9N   ceil(encoded_bits / 8)  payload (Huffman-encoded data)
//
// Bit order in the payload: most-significant bit of each byte first.
// Padding: the unused low bits of the final byte are 0.
//          padding bits = (8 - encoded_bits % 8) % 8
//
// Tree rebuilding rule (must match Nathnael's tree builder, Member 3):
//   * A min-priority queue ordered by (frequency, smallest symbol in subtree).
//   * Repeatedly pop two nodes A then B; create parent with
//     left = A, right = B, frequency = A+B, min symbol = min(A, B).
//   * Code bit 0 = go left, 1 = go right.
//   * Special case: one distinct symbol -> the root is a leaf and every
//     occurrence is encoded as a single bit '0' (encoded_bits = original_size).
//   * Empty file: symbol_count = 0, original_size = 0, encoded_bits = 0.

#ifndef HUFFMAN_FORMAT_HPP
#define HUFFMAN_FORMAT_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace huffman {

constexpr std::array<std::uint8_t, 4> kMagic{{'H', 'U', 'F', 'F'}};
constexpr std::uint8_t kFormatVersion = 1;
constexpr std::size_t kFixedHeaderSize = 28;   // bytes before the table
constexpr std::size_t kTableEntrySize = 9;     // 1 symbol + 8 frequency
constexpr std::uint16_t kMaxSymbols = 256;

struct FrequencyEntry {
    std::uint8_t symbol = 0;
    std::uint64_t frequency = 0;
};

struct CompressedHeader {
    std::uint8_t version = kFormatVersion;
    std::uint64_t original_size = 0;
    std::uint64_t encoded_bits = 0;
    std::uint32_t crc32 = 0;
    std::vector<FrequencyEntry> table;  // ascending by symbol

    // Total header size in bytes, including the frequency table.
    std::size_t sizeInBytes() const {
        return kFixedHeaderSize + table.size() * kTableEntrySize;
    }
};

// CRC-32 (IEEE 802.3, polynomial 0xEDB88320), same as zlib's crc32().
std::uint32_t crc32(const std::uint8_t* data, std::size_t length);
inline std::uint32_t crc32(const std::vector<std::uint8_t>& data) {
    return crc32(data.data(), data.size());
}

}  // namespace huffman

#endif  // HUFFMAN_FORMAT_HPP
