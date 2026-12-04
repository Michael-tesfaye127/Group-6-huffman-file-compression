#include "huffman/bit_reader.hpp"

#include <stdexcept>
#include <string>

namespace huffman {

BitReader::BitReader(std::istream& in, std::uint8_t paddingBits)
    : in_(in), paddingBits_(paddingBits) {
    if (paddingBits_ > 7U) {
        throw std::invalid_argument("BitReader: paddingBits must be in the range 0..7.");
    }
    if (in_.bad()) {
        throw std::runtime_error("BitReader: input stream is in a bad state.");
    }

    const int first = in_.get();
    if (in_.bad()) {
        throw std::runtime_error("BitReader: failed reading initial byte from input stream.");
    }

    if (first == std::char_traits<char>::eof()) {
        if (paddingBits_ > 0U) {
            throw std::invalid_argument("BitReader: non-zero paddingBits specified for empty stream.");
        }
        hasCurrentByte_ = false;
        hasNextByte_ = false;
        validBitsInCurrentByte_ = 0U;
        return;
    }

    currentByte_ = static_cast<std::uint8_t>(first);
    hasCurrentByte_ = true;

    const int second = in_.get();
    if (in_.bad()) {
        throw std::runtime_error("BitReader: failed reading lookahead byte from input stream.");
    }

    if (second != std::char_traits<char>::eof()) {
        nextByte_ = static_cast<std::uint8_t>(second);
        hasNextByte_ = true;
    } else {
        hasNextByte_ = false;
    }

    validBitsInCurrentByte_ = hasNextByte_
                                  ? 8U
                                  : static_cast<std::uint8_t>(8U - paddingBits_);
}

std::optional<bool> BitReader::readBit() {
    if (!hasMoreBits()) {
        return std::nullopt;
    }

    const bool bit = ((currentByte_ >> (7U - bitIndex_)) & 1U) != 0U;
    ++bitIndex_;
    ++totalBitsRead_;

    if (bitIndex_ == validBitsInCurrentByte_) {
        advanceByte();
    }

    return bit;
}

bool BitReader::readBit(bool& outBit) {
    const std::optional<bool> bit = readBit();
    if (!bit.has_value()) {
        return false;
    }
    outBit = bit.value();
    return true;
}

std::optional<std::uint64_t> BitReader::readBits(std::size_t numBits) {
    if (numBits > 64U) {
        throw std::invalid_argument("BitReader::readBits: numBits cannot exceed 64.");
    }

    std::uint64_t result = 0ULL;
    for (std::size_t i = 0U; i < numBits; ++i) {
        const std::optional<bool> bit = readBit();
        if (!bit.has_value()) {
            return std::nullopt;
        }
        result = (result << 1U) | (bit.value() ? 1ULL : 0ULL);
    }
    return result;
}

std::optional<std::uint8_t> BitReader::readByte() {
    const std::optional<std::uint64_t> value = readBits(8U);
    if (!value.has_value()) {
        return std::nullopt;
    }
    return static_cast<std::uint8_t>(value.value());
}

bool BitReader::hasMoreBits() const noexcept {
    return hasCurrentByte_ && bitIndex_ < validBitsInCurrentByte_;
}

std::size_t BitReader::totalBitsRead() const noexcept {
    return totalBitsRead_;
}

void BitReader::advanceByte() {
    if (!hasNextByte_) {
        hasCurrentByte_ = false;
        bitIndex_ = 0U;
        validBitsInCurrentByte_ = 0U;
        return;
    }

    currentByte_ = nextByte_;
    bitIndex_ = 0U;

    const int next = in_.get();
    if (in_.bad()) {
        throw std::runtime_error("BitReader: failed reading from input stream.");
    }

    if (next != std::char_traits<char>::eof()) {
        nextByte_ = static_cast<std::uint8_t>(next);
        hasNextByte_ = true;
    } else {
        hasNextByte_ = false;
    }

    validBitsInCurrentByte_ = hasNextByte_
                                  ? 8U
                                  : static_cast<std::uint8_t>(8U - paddingBits_);
}

}  // namespace huffman
