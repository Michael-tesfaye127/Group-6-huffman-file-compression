#include "huffman/compressor.hpp"

#include "huffman/bit_writer.hpp"
#include "huffman/code_generator.hpp"
#include "huffman/crc32.hpp"
#include "huffman/file_format.hpp"

#include <array>
#include <chrono>
#include <fstream>
#include <istream>
#include <ostream>
#include <stdexcept>

namespace huffman {

namespace {

constexpr std::size_t kReadBufferSize = 65536U;

void validateCodeTableForHeader(const CompressedFileHeader& header, const CodeTable& codeTable) {
    for (const auto& entry : header.entries) {
        if (!codeTable.hasCode(entry.symbol)) {
            throw std::invalid_argument(
                "Compressor: CodeTable is missing a Huffman code for a present byte.");
        }
    }
}

void writeUint32LE(std::ostream& out, std::uint32_t value) {
    char bytes[4]{};
    for (std::size_t i = 0U; i < 4U; ++i) {
        bytes[i] = static_cast<char>((value >> (i * 8U)) & 0xFFU);
    }
    out.write(bytes, 4);
}

void writeUint64LE(std::ostream& out, std::uint64_t value) {
    char bytes[8]{};
    for (std::size_t i = 0U; i < 8U; ++i) {
        bytes[i] = static_cast<char>((value >> (i * 8U)) & 0xFFULL);
    }
    out.write(bytes, 8);
}

}  // namespace

CompressionStats CompressionStats::compute(std::uint64_t originalSizeBytes,
                                           std::uint64_t headerSizeBytes,
                                           std::uint64_t payloadSizeBytes,
                                           std::uint64_t encodedBits,
                                           std::uint8_t paddingBits,
                                           std::uint32_t crc32,
                                           double executionTimeMs) noexcept {
    CompressionStats stats;
    stats.originalSizeBytes = originalSizeBytes;
    stats.headerSizeBytes = headerSizeBytes;
    stats.payloadSizeBytes = payloadSizeBytes;
    stats.compressedSizeBytes = headerSizeBytes + payloadSizeBytes;
    stats.encodedBits = encodedBits;
    stats.paddingBits = paddingBits;
    stats.crc32 = crc32;
    stats.executionTimeMs = executionTimeMs;

    if (originalSizeBytes > 0U) {
        stats.compressionRatio = static_cast<double>(stats.compressedSizeBytes) /
                                 static_cast<double>(originalSizeBytes);
        stats.spaceSavedPercent = (1.0 - stats.compressionRatio) * 100.0;
    }

    return stats;
}

CompressionStats Compressor::compressFile(
    const std::string& inputPath,
    const std::string& outputPath,
    const std::array<std::uint64_t, kAlphabetSize>& frequencies,
    const CodeTable& codeTable) {
    std::ifstream in(inputPath, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("Compressor::compressFile: failed to open input file: " + inputPath);
    }

    std::ofstream out(outputPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Compressor::compressFile: failed to open output file: " + outputPath);
    }

    return compressStream(in, out, frequencies, codeTable);
}

CompressionStats Compressor::compressFile(
    const std::string& inputPath,
    const std::string& outputPath,
    const std::array<std::uint64_t, kAlphabetSize>& frequencies,
    const HuffmanNode* treeRoot) {
    const CodeTable codeTable = HuffmanCodeGenerator::generate(treeRoot);
    return compressFile(inputPath, outputPath, frequencies, codeTable);
}

CompressionStats Compressor::compressStream(
    std::istream& in,
    std::ostream& out,
    const std::array<std::uint64_t, kAlphabetSize>& frequencies,
    const CodeTable& codeTable) {
    if (!in.good()) {
        throw std::invalid_argument("Compressor::compressStream: input stream is not in a good state.");
    }
    if (!out.good()) {
        throw std::invalid_argument("Compressor::compressStream: output stream is not in a good state.");
    }

    const auto startTime = std::chrono::steady_clock::now();

    const CompressedFileHeader header = CompressedFileHeader::fromFrequencies(frequencies, 0U, 0U, 0U);
    validateCodeTableForHeader(header, codeTable);

    const std::streampos headerStartPos = out.tellp();
    writeCompressedHeader(out, header);

    std::uint64_t payloadBytes = 0U;
    std::uint64_t encodedBits = 0U;
    std::uint8_t paddingBits = 0U;
    std::uint32_t crcValue = 0U;

    if (header.originalSize == 0U) {
        if (in.peek() != std::char_traits<char>::eof()) {
            throw std::runtime_error(
                "Compressor::compressStream: input stream is non-empty but frequency total is 0.");
        }
        if (in.bad()) {
            throw std::runtime_error("Compressor::compressStream: failed reading empty input stream.");
        }
        out.flush();
        if (!out.good()) {
            throw std::runtime_error("Compressor::compressStream: failed flushing output stream.");
        }
    } else {
        BitWriter writer(out);
        std::array<char, kReadBufferSize> buffer{};
        std::uint64_t bytesRead = 0U;

        while (in) {
            in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize count = in.gcount();
            if (count > 0) {
                crcValue = crc32Update(
                    crcValue,
                    reinterpret_cast<const std::uint8_t*>(buffer.data()),
                    static_cast<std::size_t>(count));
            }
            for (std::streamsize i = 0; i < count; ++i) {
                const auto byte = static_cast<std::uint8_t>(buffer[static_cast<std::size_t>(i)]);
                const auto code = codeTable.findCode(byte);
                if (!code.has_value()) {
                    throw std::runtime_error(
                        "Compressor::compressStream: input byte has no Huffman code in CodeTable.");
                }
                writer.writeCode(code.value());
            }
            bytesRead += static_cast<std::uint64_t>(count);
        }

        if (in.bad()) {
            throw std::runtime_error("Compressor::compressStream: error reading from input stream.");
        }
        if (bytesRead != header.originalSize) {
            throw std::runtime_error(
                "Compressor::compressStream: input size does not match frequency table total.");
        }

        paddingBits = writer.flush();
        encodedBits = static_cast<std::uint64_t>(writer.totalBitsWritten());
        payloadBytes = static_cast<std::uint64_t>(writer.totalBytesWritten());

        if (headerStartPos == std::streampos(-1)) {
            throw std::runtime_error(
                "Compressor::compressStream: output stream is not seekable to update header metadata.");
        }

        out.seekp(headerStartPos + static_cast<std::streamoff>(CompressedFileHeader::kPaddingBitsOffset));
        out.put(static_cast<char>(paddingBits));

        out.seekp(headerStartPos + static_cast<std::streamoff>(CompressedFileHeader::kEncodedBitsOffset));
        writeUint64LE(out, encodedBits);
        writeUint32LE(out, crcValue);

        out.seekp(0, std::ios::end);
        out.flush();
        if (!out.good()) {
            throw std::runtime_error(
                "Compressor::compressStream: failed updating compressed header metadata.");
        }
    }

    const auto endTime = std::chrono::steady_clock::now();
    const double elapsedMs =
        std::chrono::duration<double, std::milli>(endTime - startTime).count();

    return CompressionStats::compute(header.originalSize,
                                     header.serializedSize(),
                                     payloadBytes,
                                     encodedBits,
                                     paddingBits,
                                     crcValue,
                                     elapsedMs);
}

CompressionStats Compressor::compressStream(
    std::istream& in,
    std::ostream& out,
    const std::array<std::uint64_t, kAlphabetSize>& frequencies,
    const HuffmanNode* treeRoot) {
    const CodeTable codeTable = HuffmanCodeGenerator::generate(treeRoot);
    return compressStream(in, out, frequencies, codeTable);
}

}  // namespace huffman
