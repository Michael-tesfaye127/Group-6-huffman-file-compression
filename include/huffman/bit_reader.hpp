#pragma once

#include <cstddef>
#include <cstdint>
#include <istream>
#include <optional>

namespace huffman {

/**
 * @brief Reads individual bits (MSB-first) from a binary input stream,
 *        respecting trailing padding bits in an incomplete final byte.
 */
class BitReader {
public:
    /**
     * @brief Constructs a BitReader for the given binary input stream.
     * @param in Binary input stream.
     * @param paddingBits Number of trailing padding bits (0-7) in the final byte.
     * @throws std::invalid_argument if paddingBits > 7, or if paddingBits > 0 on an empty stream.
     * @throws std::runtime_error if the input stream encounters a read error.
     */
    explicit BitReader(std::istream& in, std::uint8_t paddingBits = 0);

    BitReader(const BitReader&) = delete;
    BitReader& operator=(const BitReader&) = delete;

    /**
     * @brief Reads the next bit from the stream.
     * @return true/false for the next bit, or std::nullopt if no payload bits remain.
     * @throws std::runtime_error if a stream read error occurs.
     */
    std::optional<bool> readBit();

    /**
     * @brief Reads the next bit into `outBit`.
     * @return true if a bit was read, false if at end of payload bits.
     * @throws std::runtime_error if a stream read error occurs.
     */
    bool readBit(bool& outBit);

    /**
     * @brief Reads `numBits` (0-64) in MSB-first order into a 64-bit unsigned integer.
     * @return The assembled value, or std::nullopt if fewer than `numBits` remain.
     * @throws std::invalid_argument if numBits > 64.
     * @throws std::runtime_error if a stream read error occurs.
     */
    std::optional<std::uint64_t> readBits(std::size_t numBits);

    /**
     * @brief Reads a full 8-bit byte in MSB-first order.
     * @return The byte value, or std::nullopt if fewer than 8 bits remain.
     * @throws std::runtime_error if a stream read error occurs.
     */
    std::optional<std::uint8_t> readByte();

    /**
     * @brief Returns true if at least one unread payload bit remains.
     */
    bool hasMoreBits() const noexcept;

    /**
     * @brief Returns the total number of payload bits read so far.
     */
    std::size_t totalBitsRead() const noexcept;

private:
    void advanceByte();

    std::istream& in_;
    std::uint8_t paddingBits_{0};
    std::uint8_t currentByte_{0};
    std::uint8_t nextByte_{0};
    std::uint8_t bitIndex_{0};
    std::uint8_t validBitsInCurrentByte_{0};
    bool hasCurrentByte_{false};
    bool hasNextByte_{false};
    std::size_t totalBitsRead_{0};
};

}  // namespace huffman
