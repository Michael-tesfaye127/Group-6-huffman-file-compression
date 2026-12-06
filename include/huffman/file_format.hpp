#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <vector>

namespace huffman {

/**
 * @brief Binary header specification for Group 6 compressed Huffman files.
 *
 * All multi-byte integers are serialized in little-endian byte order:
 *   [0..3]   4 bytes  : Magic signature ("HUF6")
 *   [4]      1 byte   : Format version (1)
 *   [5]      1 byte   : Trailing zero-padding bits in final payload byte (0..7)
 *   [6..13]  8 bytes  : Original uncompressed file size in bytes (uint64_t)
 *   [14..15] 2 bytes  : Number of unique byte symbols stored (0..256, uint16_t)
 *   [16..]   9 bytes * uniqueSymbols : Sorted (uint8_t byte, uint64_t frequency) pairs
 */
struct CompressedFileHeader {
    static constexpr std::array<std::uint8_t, 4> kMagic{'H', 'U', 'F', '6'};
    static constexpr std::uint8_t kFormatVersion = 1U;
    static constexpr std::size_t kPaddingBitsOffset = 5U;
    static constexpr std::size_t kFixedHeaderSize = 16U;
    static constexpr std::size_t kEntrySize = 9U;

    struct FrequencyEntry {
        std::uint8_t byte{0};
        std::uint64_t frequency{0};
    };

    std::uint8_t version{kFormatVersion};
    std::uint8_t paddingBits{0};
    std::uint64_t originalSize{0};
    std::vector<FrequencyEntry> entries{};

    /**
     * @brief Returns the serialized byte size of this header.
     */
    std::uint64_t serializedSize() const noexcept;

    /**
     * @brief Builds a header from a 256-entry byte frequency table.
     *
     * Entries with frequency > 0 are stored in ascending byte order (0..255),
     * and `originalSize` is computed as the sum of all frequencies.
     *
     * @throws std::overflow_error if total byte count overflows uint64_t.
     */
    static CompressedFileHeader fromFrequencies(
        const std::array<std::uint64_t, 256>& frequencies,
        std::uint8_t paddingBits = 0U);
};

/**
 * @brief Serializes a CompressedFileHeader to a binary output stream.
 * @throws std::invalid_argument if paddingBits > 7, entries > 256, or stream is invalid.
 * @throws std::runtime_error if writing to the stream fails.
 */
void writeCompressedHeader(std::ostream& out, const CompressedFileHeader& header);

}  // namespace huffman
