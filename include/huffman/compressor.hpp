#pragma once

#include "huffman/code_table.hpp"
#include "huffman/huffman_node.hpp"

#include <array>
#include <cstdint>
#include <iosfwd>
#include <string>

namespace huffman {

/**
 * @brief Summary metrics produced by compressing a file or stream.
 */
struct CompressionStats {
    std::uint64_t originalSizeBytes{0};
    std::uint64_t compressedSizeBytes{0};
    std::uint64_t headerSizeBytes{0};
    std::uint64_t payloadSizeBytes{0};
    std::uint64_t encodedBits{0};
    std::uint8_t paddingBits{0};
    std::uint32_t crc32{0};
    double compressionRatio{0.0};
    double spaceSavedPercent{0.0};
    double executionTimeMs{0.0};

    /**
     * @brief Computes derived ratio and space-saved metrics from byte sizes.
     */
    static CompressionStats compute(std::uint64_t originalSizeBytes,
                                    std::uint64_t headerSizeBytes,
                                    std::uint64_t payloadSizeBytes,
                                    std::uint64_t encodedBits,
                                    std::uint8_t paddingBits,
                                    std::uint32_t crc32,
                                    double executionTimeMs) noexcept;
};

/**
 * @brief Compresses input files or binary streams using generated Huffman codes
 *        and writes the binary header + bit-packed compressed payload.
 */
class Compressor {
public:
    static constexpr std::size_t kAlphabetSize = 256U;

    /**
     * @brief Compresses `inputPath` to `outputPath` using an existing CodeTable.
     *
     * @param inputPath Path to the source file (opened in binary mode).
     * @param outputPath Path to the destination compressed file (opened in binary mode).
     * @param frequencies Byte frequencies (0..255) computed by frequency analysis.
     * @param codeTable Huffman code table generated from the Huffman tree.
     * @return CompressionStats containing sizes, ratio, space saved, and timing.
     * @throws std::invalid_argument if a present byte lacks a Huffman code.
     * @throws std::runtime_error if file I/O fails or input length mismatches `frequencies`.
     */
    static CompressionStats compressFile(const std::string& inputPath,
                                         const std::string& outputPath,
                                         const std::array<std::uint64_t, kAlphabetSize>& frequencies,
                                         const CodeTable& codeTable);

    /**
     * @brief Compresses `inputPath` to `outputPath` from a Huffman tree root.
     *
     * Uses HuffmanCodeGenerator::generate(treeRoot) to build the CodeTable.
     */
    static CompressionStats compressFile(const std::string& inputPath,
                                         const std::string& outputPath,
                                         const std::array<std::uint64_t, kAlphabetSize>& frequencies,
                                         const HuffmanNode* treeRoot);

    /**
     * @brief Compresses a binary input stream into a seekable binary output stream.
     *
     * Writes the binary header, encodes every input byte via BitWriter, flushes
     * remaining bits, updates the header's padding-bit count, and returns stats.
     */
    static CompressionStats compressStream(std::istream& in,
                                           std::ostream& out,
                                           const std::array<std::uint64_t, kAlphabetSize>& frequencies,
                                           const CodeTable& codeTable);

    /**
     * @brief Overload that generates the CodeTable from `treeRoot` before compressing.
     */
    static CompressionStats compressStream(std::istream& in,
                                           std::ostream& out,
                                           const std::array<std::uint64_t, kAlphabetSize>& frequencies,
                                           const HuffmanNode* treeRoot);
};

}  // namespace huffman
