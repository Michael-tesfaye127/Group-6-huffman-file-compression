// decompressor.hpp
// Member 6 (Tsion Birhanu): File Decompression and Verification.

#pragma once

#include "huffman/file_format.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace huffman {

enum class DecompressError {
    FileNotFound,
    ReadFailed,
    WriteFailed,
    TooSmall,            // shorter than the fixed header
    BadMagic,            // not a .huf file (magic != HUF6)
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

// Parses and validates the unified 28-byte HUF6 header at the start of `file`.
// Throws DecompressionException on any problem.
CompressedFileHeader parseHeader(const std::vector<std::uint8_t>& file);

struct DecompressionResult {
    std::vector<std::uint8_t> data;
    CompressedFileHeader header;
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

struct VerificationResult {
    bool identical = false;
    std::uint64_t size_a = 0;
    std::uint64_t size_b = 0;
    std::uint64_t first_difference = 0;
    std::string message;
};

VerificationResult verifyFiles(const std::string& path_a,
                               const std::string& path_b);

VerificationResult verifyBuffers(const std::vector<std::uint8_t>& a,
                                 const std::vector<std::uint8_t>& b);

std::vector<std::uint8_t> readWholeFile(const std::string& path);
void writeWholeFile(const std::string& path,
                    const std::vector<std::uint8_t>& data);

}  // namespace huffman
