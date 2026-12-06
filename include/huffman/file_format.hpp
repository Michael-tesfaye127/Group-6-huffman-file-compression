#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <vector>

namespace huffman {

struct FrequencyEntry {
    std::uint8_t symbol{0};
    std::uint64_t frequency{0};
};

/**
 * @brief Unified binary header specification for Group 6 compressed Huffman files (.huf).
 *
 * All multi-byte integers are serialized in little-endian byte order:
 *   [0..3]   4 bytes  : Magic signature ("HUF6")
 *   [4]      1 byte   : Format version (1)
 *   [5]      1 byte   : Trailing zero-padding bits in final payload byte (0..7)
 *   [6..7]   2 bytes  : Number of unique byte symbols stored (0..256, uint16_t)
 *   [8..15]  8 bytes  : Original uncompressed file size in bytes (uint64_t)
 *   [16..23] 8 bytes  : Meaningful encoded payload bit count (uint64_t)
 *   [24..27] 4 bytes  : IEEE 802.3 CRC-32 of original uncompressed data (uint32_t)
 *   [28..]   9 bytes * uniqueSymbols : Strictly ascending (uint8_t symbol, uint64_t frequency) pairs
 */
struct CompressedFileHeader {
    static constexpr std::array<std::uint8_t, 4> kMagic{'H', 'U', 'F', '6'};
    static constexpr std::uint8_t kFormatVersion = 1U;
    static constexpr std::size_t kPaddingBitsOffset = 5U;
    static constexpr std::size_t kEncodedBitsOffset = 16U;
    static constexpr std::size_t kCrc32Offset = 24U;
    static constexpr std::size_t kFixedHeaderSize = 28U;
    static constexpr std::size_t kEntrySize = 9U;
    static constexpr std::uint16_t kMaxSymbols = 256U;

    using FrequencyEntry = huffman::FrequencyEntry;

    std::uint8_t version{kFormatVersion};
    std::uint8_t paddingBits{0};
    std::uint64_t originalSize{0};
    std::uint64_t encodedBits{0};
    std::uint32_t crc32{0};
    std::vector<FrequencyEntry> entries{};

    /**
     * @brief Returns the serialized byte size of this header.
     */
    std::uint64_t serializedSize() const noexcept;

    /**
     * @brief Builds a header from a 256-entry byte frequency table.
     *
     * Entries with frequency > 0 are stored in ascending symbol order (0..255),
     * and `originalSize` is computed as the sum of all frequencies.
     *
     * @throws std::overflow_error if total byte count overflows uint64_t.
     */
    static CompressedFileHeader fromFrequencies(
        const std::array<std::uint64_t, 256>& frequencies,
        std::uint8_t paddingBits = 0U,
        std::uint64_t encodedBits = 0U,
        std::uint32_t crc32 = 0U);
};

/**
 * @brief Serializes a CompressedFileHeader to a binary output stream.
 * @throws std::invalid_argument if paddingBits > 7, entries > 256, or stream is invalid.
 * @throws std::runtime_error if writing to the stream fails.
 */
void writeCompressedHeader(std::ostream& out, const CompressedFileHeader& header);

}  // namespace huffman
