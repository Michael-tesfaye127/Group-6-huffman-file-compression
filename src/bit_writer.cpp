#include "huffman/bit_writer.hpp"

#include <stdexcept>

namespace huffman {

BitWriter::BitWriter(std::ostream& out) : out_(out) {
    if (!out_.good()) {
        throw std::invalid_argument("BitWriter: output stream is not in a good state.");
    }
}

void BitWriter::writeBit(bool bit) {
    if (flushed_) {
        throw std::logic_error("BitWriter::writeBit: cannot write after flush().");
    }

    if (bit) {
        currentByte_ |= static_cast<std::uint8_t>(1U << (7U - bitCount_));
    }
    ++bitCount_;
    ++totalBitsWritten_;

    if (bitCount_ == 8U) {
        emitCurrentByte();
    }
}

void BitWriter::writeBits(std::uint64_t value, std::size_t numBits) {
    if (numBits > 64U) {
        throw std::invalid_argument("BitWriter::writeBits: numBits cannot exceed 64.");
    }
    if (flushed_) {
        throw std::logic_error("BitWriter::writeBits: cannot write after flush().");
    }

    for (std::size_t i = numBits; i > 0U; --i) {
        const bool bit = ((value >> (i - 1U)) & 1ULL) != 0ULL;
        writeBit(bit);
    }
}

void BitWriter::writeCode(std::string_view code) {
    if (flushed_) {
        throw std::logic_error("BitWriter::writeCode: cannot write after flush().");
    }

    for (char ch : code) {
        if (ch != '0' && ch != '1') {
            throw std::invalid_argument("BitWriter::writeCode: code contains non-binary character.");
        }
    }

    for (char ch : code) {
        writeBit(ch == '1');
    }
}

void BitWriter::writeByte(std::uint8_t byte) {
    writeBits(static_cast<std::uint64_t>(byte), 8U);
}

std::uint8_t BitWriter::flush() {
    if (flushed_) {
        return finalPaddingBits_;
    }

    finalPaddingBits_ = (bitCount_ == 0U)
                            ? 0U
                            : static_cast<std::uint8_t>(8U - bitCount_);
    if (bitCount_ > 0U) {
        emitCurrentByte();
    }

    out_.flush();
    if (!out_.good()) {
        throw std::runtime_error("BitWriter::flush: failed to flush output stream.");
    }

    flushed_ = true;
    return finalPaddingBits_;
}

std::uint8_t BitWriter::paddingBits() const noexcept {
    if (flushed_) {
        return finalPaddingBits_;
    }
    return (bitCount_ == 0U) ? 0U : static_cast<std::uint8_t>(8U - bitCount_);
}

std::size_t BitWriter::totalBitsWritten() const noexcept {
    return totalBitsWritten_;
}

std::size_t BitWriter::totalBytesWritten() const noexcept {
    return totalBytesWritten_;
}

bool BitWriter::isFlushed() const noexcept {
    return flushed_;
}

void BitWriter::emitCurrentByte() {
    out_.put(static_cast<char>(currentByte_));
    if (!out_.good()) {
        throw std::runtime_error("BitWriter: failed to write byte to output stream.");
    }
    currentByte_ = 0U;
    bitCount_ = 0U;
    ++totalBytesWritten_;
}

}  // namespace huffman
