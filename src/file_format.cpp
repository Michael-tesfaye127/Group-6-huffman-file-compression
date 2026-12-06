#include "huffman/file_format.hpp"

#include <limits>
#include <ostream>
#include <stdexcept>

namespace huffman {

namespace {

void writeUint16LE(std::ostream& out, std::uint16_t value) {
    const char bytes[2] = {
        static_cast<char>(value & 0xFFU),
        static_cast<char>((value >> 8U) & 0xFFU),
    };
    out.write(bytes, 2);
}

void writeUint64LE(std::ostream& out, std::uint64_t value) {
    char bytes[8]{};
    for (std::size_t i = 0U; i < 8U; ++i) {
        bytes[i] = static_cast<char>((value >> (i * 8U)) & 0xFFULL);
    }
    out.write(bytes, 8);
}

}  // namespace

std::uint64_t CompressedFileHeader::serializedSize() const noexcept {
    return static_cast<std::uint64_t>(kFixedHeaderSize) +
           static_cast<std::uint64_t>(entries.size()) *
               static_cast<std::uint64_t>(kEntrySize);
}

CompressedFileHeader CompressedFileHeader::fromFrequencies(
    const std::array<std::uint64_t, 256>& frequencies,
    std::uint8_t paddingBits) {
    if (paddingBits > 7U) {
        throw std::invalid_argument("CompressedFileHeader: paddingBits must be in range 0..7.");
    }

    CompressedFileHeader header;
    header.version = kFormatVersion;
    header.paddingBits = paddingBits;
    header.originalSize = 0U;

    for (std::size_t i = 0U; i < frequencies.size(); ++i) {
        const std::uint64_t freq = frequencies[i];
        if (freq == 0U) {
            continue;
        }
        if (header.originalSize > (std::numeric_limits<std::uint64_t>::max)() - freq) {
            throw std::overflow_error("CompressedFileHeader: total byte count overflows uint64_t.");
        }
        header.originalSize += freq;
        header.entries.push_back(FrequencyEntry{static_cast<std::uint8_t>(i), freq});
    }

    return header;
}

void writeCompressedHeader(std::ostream& out, const CompressedFileHeader& header) {
    if (!out.good()) {
        throw std::invalid_argument("writeCompressedHeader: output stream is not in a good state.");
    }
    if (header.paddingBits > 7U) {
        throw std::invalid_argument("writeCompressedHeader: paddingBits must be in range 0..7.");
    }
    if (header.entries.size() > 256U) {
        throw std::invalid_argument("writeCompressedHeader: entry count cannot exceed 256.");
    }

    out.write(reinterpret_cast<const char*>(CompressedFileHeader::kMagic.data()),
              static_cast<std::streamsize>(CompressedFileHeader::kMagic.size()));
    out.put(static_cast<char>(header.version));
    out.put(static_cast<char>(header.paddingBits));
    writeUint64LE(out, header.originalSize);
    writeUint16LE(out, static_cast<std::uint16_t>(header.entries.size()));

    for (const auto& entry : header.entries) {
        out.put(static_cast<char>(entry.byte));
        writeUint64LE(out, entry.frequency);
    }

    if (!out.good()) {
        throw std::runtime_error("writeCompressedHeader: failed writing header to output stream.");
    }
}

}  // namespace huffman
