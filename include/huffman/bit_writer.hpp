#pragma once

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string_view>

namespace huffman {

/**
 * @brief Packs individual bits into 8-bit bytes (MSB-first) and writes them
 *        to an output stream, handling incomplete final bytes via zero-padding.
 */
class BitWriter {
public:
    /**
     * @brief Constructs a BitWriter writing to the given output stream.
     * @param out Binary output stream (must be in a good state).
     * @throws std::invalid_argument if the stream is not in a good state.
     */
    explicit BitWriter(std::ostream& out);

    BitWriter(const BitWriter&) = delete;
    BitWriter& operator=(const BitWriter&) = delete;

    /**
     * @brief Writes a single bit (true -> 1, false -> 0) in MSB-first order.
     * @throws std::logic_error if called after flush().
     * @throws std::runtime_error if writing to the underlying stream fails.
     */
    void writeBit(bool bit);

    /**
     * @brief Writes the lowest `numBits` bits of `value` in MSB-first order.
     * @param value Source integer containing the bits.
     * @param numBits Number of bits to write (0-64).
     * @throws std::invalid_argument if numBits > 64.
     * @throws std::logic_error if called after flush().
     * @throws std::runtime_error if writing to the underlying stream fails.
     */
    void writeBits(std::uint64_t value, std::size_t numBits);

    /**
     * @brief Writes a sequence of bits represented by '0' and '1' characters.
     * @param code String view of '0' and '1' characters (empty is a no-op).
     * @throws std::invalid_argument if any character is not '0' or '1'.
     * @throws std::logic_error if called after flush().
     * @throws std::runtime_error if writing to the underlying stream fails.
     */
    void writeCode(std::string_view code);

    /**
     * @brief Writes a full 8-bit byte in MSB-first order.
     * @throws std::logic_error if called after flush().
     * @throws std::runtime_error if writing to the underlying stream fails.
     */
    void writeByte(std::uint8_t byte);

    /**
     * @brief Flushes any buffered bits to the output stream, padding an
     *        incomplete final byte with trailing 0-bits.
     *
     * Calling flush() multiple times is idempotent and returns the same
     * padding bit count without writing additional bytes.
     *
     * @return Number of zero-padding bits added to the final byte (0-7).
     * @throws std::runtime_error if writing or flushing the stream fails.
     */
    std::uint8_t flush();

    /**
     * @brief Returns the number of padding bits (0-7) needed for the current
     *        incomplete byte (or the padding bits written if already flushed).
     */
    std::uint8_t paddingBits() const noexcept;

    /**
     * @brief Returns the total number of payload bits written (excluding padding).
     */
    std::size_t totalBitsWritten() const noexcept;

    /**
     * @brief Returns the total number of bytes emitted to the stream so far.
     */
    std::size_t totalBytesWritten() const noexcept;

    /**
     * @brief Returns true if flush() has already been called.
     */
    bool isFlushed() const noexcept;

private:
    void emitCurrentByte();

    std::ostream& out_;
    std::uint8_t currentByte_{0};
    std::uint8_t bitCount_{0};
    std::uint8_t finalPaddingBits_{0};
    std::size_t totalBitsWritten_{0};
    std::size_t totalBytesWritten_{0};
    bool flushed_{false};
};

}  // namespace huffman
