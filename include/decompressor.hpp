// decompressor.hpp
// Member 6 (Tsion Birhanu): File Decompression and Verification.
//
// Responsibilities covered here:
//   * Read and validate compressed file headers
//   * Reconstruct the Huffman tree
//   * Decode compressed binary data
//   * Restore the original file
//   * Verify restored files byte by byte
//   * Detect corrupted / invalid input and handle edge cases

#ifndef DECOMPRESSOR_HPP
#define DECOMPRESSOR_HPP

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "huffman_format.hpp"

namespace huffman {

// ---------------------------------------------------------------- errors

enum class DecompressError {
    FileNotFound,
    ReadFailed,
    WriteFailed,
    TooSmall,            // shorter than the fixed header
    BadMagic,            // not a .huf file
    UnsupportedVersion,
    CorruptHeader,       // impossible values in the header / table
    TruncatedData,       // payload shorter than encoded_bits says
    TrailingData,        // extra bytes after the payload
    CorruptData,         // bits do not decode to original_size symbols
    ChecksumMismatch     // decoded bytes do not match stored CRC-32
};

const char* errorCodeName(DecompressError code);

class DecompressionException : public std::runtime_error {
public:
    DecompressionException(DecompressError code, const std::string& message)
        : std::runtime_error(message), code_(code) {}
    DecompressError code() const noexcept { return code_; }

private:
    DecompressError code_;
};

// --------------------------------------------------------- tree rebuild

// Flat tree representation: nodes stored in a vector, children by index.
struct DecodeNode {
    std::uint64_t frequency = 0;
    std::int32_t left = -1;    // -1 => leaf
    std::int32_t right = -1;
    std::uint8_t symbol = 0;   // valid for leaves
    std::uint8_t min_symbol = 0;
    bool isLeaf() const { return left < 0 && right < 0; }
};

struct DecodeTree {
    std::vector<DecodeNode> nodes;
    std::int32_t root = -1;    // -1 => empty tree (empty file)
};

// Rebuilds the Huffman tree from the frequency table using the agreed
// deterministic tie-breaking rule (see huffman_format.hpp).
DecodeTree rebuildTree(const std::vector<FrequencyEntry>& table);

// Code length (depth) of every symbol in the tree; 0 for absent symbols.
// For a single-leaf tree the length is 1.
std::vector<std::uint32_t> codeLengths(const DecodeTree& tree);

// -------------------------------------------------------- header reading

// Parses and validates the header at the start of `file`.
// Throws DecompressionException on any problem.
CompressedHeader parseHeader(const std::vector<std::uint8_t>& file);

// ---------------------------------------------------------- decompression

struct DecompressionResult {
    std::vector<std::uint8_t> data;   // restored original bytes
    CompressedHeader header;
    std::uint64_t compressed_size = 0;
    bool checksum_ok = false;
};

// Decompresses an in-memory .huf file. Throws DecompressionException.
DecompressionResult decompressBuffer(const std::vector<std::uint8_t>& file);

struct DecompressionStats {
    std::uint64_t compressed_size = 0;
    std::uint64_t restored_size = 0;
    std::uint32_t unique_symbols = 0;
    std::uint32_t crc32 = 0;
    bool checksum_ok = false;
    double elapsed_ms = 0.0;
};

// Reads `input_path`, decompresses it and writes `output_path`.
// The output file is only written if decoding and CRC check succeed.
DecompressionStats decompressFile(const std::string& input_path,
                                  const std::string& output_path);

// -------------------------------------------------------- verification

struct VerificationResult {
    bool identical = false;
    std::uint64_t size_a = 0;
    std::uint64_t size_b = 0;
    // Index of the first differing byte (or the shorter size if one file is
    // a prefix of the other). Meaningless when identical == true.
    std::uint64_t first_difference = 0;
    std::string message;
};

// Compares two files byte by byte (streamed, works for large files).
VerificationResult verifyFiles(const std::string& path_a,
                               const std::string& path_b);

// Compares two in-memory buffers byte by byte.
VerificationResult verifyBuffers(const std::vector<std::uint8_t>& a,
                                 const std::vector<std::uint8_t>& b);

// ---------------------------------------------------------------- helpers

std::vector<std::uint8_t> readWholeFile(const std::string& path);
void writeWholeFile(const std::string& path,
                    const std::vector<std::uint8_t>& data);

}  // namespace huffman

#endif  // DECOMPRESSOR_HPP
