// decompressor.cpp
// Member 6 (Tsion Birhanu): header validation, tree reconstruction,
// decoding, file restoration.

#include "huffman/decompressor.hpp"

#include "huffman/bit_reader.hpp"
#include "huffman/code_generator.hpp"
#include "huffman/crc32.hpp"
#include "huffman/huffman_tree.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

namespace huffman {

const char* errorCodeName(DecompressError code) {
    switch (code) {
        case DecompressError::FileNotFound:       return "FILE_NOT_FOUND";
        case DecompressError::ReadFailed:         return "READ_FAILED";
        case DecompressError::WriteFailed:        return "WRITE_FAILED";
        case DecompressError::TooSmall:           return "TOO_SMALL";
        case DecompressError::BadMagic:           return "BAD_MAGIC";
        case DecompressError::UnsupportedVersion: return "UNSUPPORTED_VERSION";
        case DecompressError::CorruptHeader:      return "CORRUPT_HEADER";
        case DecompressError::TruncatedData:      return "TRUNCATED_DATA";
        case DecompressError::TrailingData:       return "TRAILING_DATA";
        case DecompressError::CorruptData:        return "CORRUPT_DATA";
        case DecompressError::ChecksumMismatch:   return "CHECKSUM_MISMATCH";
    }
    return "UNKNOWN";
}

namespace {

[[noreturn]] void fail(DecompressError code, const std::string& msg) {
    throw DecompressionException(code, msg);
}

std::uint16_t readU16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

std::uint32_t readU32(const std::uint8_t* p) {
    std::uint32_t v = 0;
    for (int i = 3; i >= 0; --i) {
        v = (v << 8) | p[i];
    }
    return v;
}

std::uint64_t readU64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    for (int i = 7; i >= 0; --i) {
        v = (v << 8) | p[i];
    }
    return v;
}

}  // namespace

CompressedFileHeader parseHeader(const std::vector<std::uint8_t>& file) {
    if (file.size() < CompressedFileHeader::kFixedHeaderSize) {
        fail(DecompressError::TooSmall,
             "File is too small to be a Huffman compressed file (" +
                 std::to_string(file.size()) + " bytes).");
    }

    const std::uint8_t* p = file.data();
    for (std::size_t i = 0; i < CompressedFileHeader::kMagic.size(); ++i) {
        if (p[i] != CompressedFileHeader::kMagic[i]) {
            fail(DecompressError::BadMagic,
                 "Not a Huffman compressed file (bad magic number).");
        }
    }

    CompressedFileHeader h;
    h.version = p[4];
    if (h.version != CompressedFileHeader::kFormatVersion) {
        fail(DecompressError::UnsupportedVersion,
             "Unsupported format version " + std::to_string(h.version) + ".");
    }

    h.paddingBits = p[5];
    if (h.paddingBits > 7U) {
        fail(DecompressError::CorruptHeader,
             "Invalid padding bit count (" + std::to_string(h.paddingBits) + ").");
    }

    const std::uint16_t symbol_count = readU16(p + 6);
    h.originalSize = readU64(p + 8);
    h.encodedBits = readU64(p + 16);
    h.crc32 = readU32(p + 24);

    if (symbol_count > CompressedFileHeader::kMaxSymbols) {
        fail(DecompressError::CorruptHeader,
             "Symbol count " + std::to_string(symbol_count) + " exceeds 256.");
    }

    const std::size_t table_bytes =
        static_cast<std::size_t>(symbol_count) * CompressedFileHeader::kEntrySize;
    if (file.size() < CompressedFileHeader::kFixedHeaderSize + table_bytes) {
        fail(DecompressError::TruncatedData,
             "File ends inside the frequency table.");
    }

    if (h.originalSize == 0 || symbol_count == 0) {
        if (h.originalSize != 0 || symbol_count != 0 || h.encodedBits != 0 || h.paddingBits != 0) {
            fail(DecompressError::CorruptHeader,
                 "Inconsistent header for an empty file.");
        }
    }

    const std::uint8_t expected_padding =
        static_cast<std::uint8_t>((8U - (h.encodedBits % 8U)) % 8U);
    if (h.paddingBits != expected_padding) {
        fail(DecompressError::CorruptHeader,
             "Header paddingBits (" + std::to_string(h.paddingBits) +
                 ") does not match encoded_bits (" + std::to_string(h.encodedBits) + ").");
    }

    h.entries.reserve(symbol_count);
    std::uint64_t total = 0;
    const std::uint8_t* t = p + CompressedFileHeader::kFixedHeaderSize;
    for (std::uint16_t i = 0; i < symbol_count; ++i, t += CompressedFileHeader::kEntrySize) {
        FrequencyEntry e;
        e.symbol = t[0];
        e.frequency = readU64(t + 1);
        if (e.frequency == 0) {
            fail(DecompressError::CorruptHeader,
                 "Frequency table contains a zero frequency.");
        }
        if (!h.entries.empty() && e.symbol <= h.entries.back().symbol) {
            fail(DecompressError::CorruptHeader,
                 "Frequency table symbols are duplicated or not ascending.");
        }
        if (e.frequency > (std::numeric_limits<std::uint64_t>::max)() - total) {
            fail(DecompressError::CorruptHeader, "Frequency sum overflows.");
        }
        total += e.frequency;
        h.entries.push_back(e);
    }

    if (total != h.originalSize) {
        fail(DecompressError::CorruptHeader,
             "Frequencies sum to " + std::to_string(total) +
                 " but original size is " + std::to_string(h.originalSize) + ".");
    }

    return h;
}

DecompressionResult decompressBuffer(const std::vector<std::uint8_t>& file) {
    DecompressionResult result;
    result.compressed_size = file.size();
    result.header = parseHeader(file);
    const CompressedFileHeader& h = result.header;

    std::array<std::uint64_t, HuffmanTree::kAlphabetSize> frequencies{};
    for (const FrequencyEntry& e : h.entries) {
        frequencies[e.symbol] = e.frequency;
    }

    // Reconstruct the exact same deterministic Huffman tree: (frequency, creation_order).
    const HuffmanTree tree = HuffmanTree::build(frequencies);
    const CodeTable codeTable = HuffmanCodeGenerator::generate(tree.root());

    std::uint64_t expected_bits = 0;
    for (const FrequencyEntry& e : h.entries) {
        const std::uint64_t len = static_cast<std::uint64_t>(codeTable.getCode(e.symbol).size());
        if (e.frequency > ((std::numeric_limits<std::uint64_t>::max)() - expected_bits) / len) {
            fail(DecompressError::CorruptHeader, "Encoded bit count overflows.");
        }
        expected_bits += e.frequency * len;
    }
    if (expected_bits != h.encodedBits) {
        fail(DecompressError::CorruptHeader,
             "Header says " + std::to_string(h.encodedBits) +
                 " encoded bits but the frequency table implies " +
                 std::to_string(expected_bits) + ".");
    }

    const std::size_t header_size = static_cast<std::size_t>(h.serializedSize());
    const std::uint64_t payload_bytes = file.size() - header_size;
    const std::uint64_t needed_bytes =
        h.encodedBits / 8U + (h.encodedBits % 8U ? 1U : 0U);
    if (payload_bytes < needed_bytes) {
        fail(DecompressError::TruncatedData,
             "Compressed data is truncated: expected " +
                 std::to_string(needed_bytes) + " payload bytes, found " +
                 std::to_string(payload_bytes) + ".");
    }
    if (payload_bytes > needed_bytes) {
        fail(DecompressError::TrailingData,
             "Unexpected " + std::to_string(payload_bytes - needed_bytes) +
                 " extra bytes after the compressed data.");
    }

    const std::uint8_t* payload = file.data() + header_size;
    if (h.paddingBits != 0) {
        const std::uint8_t mask = static_cast<std::uint8_t>((1U << h.paddingBits) - 1U);
        if ((payload[needed_bytes - 1] & mask) != 0) {
            fail(DecompressError::CorruptData, "Padding bits are not zero.");
        }
    }

    result.data.reserve(static_cast<std::size_t>(h.originalSize));
    if (h.originalSize > 0) {
        std::string payloadStr(reinterpret_cast<const char*>(payload),
                               static_cast<std::size_t>(needed_bytes));
        std::istringstream payloadStream(payloadStr, std::ios::binary);
        BitReader reader(payloadStream, h.paddingBits);

        const HuffmanNode* root = tree.root();
        if (root == nullptr) {
            fail(DecompressError::CorruptHeader, "Non-empty file produced an empty Huffman tree.");
        }

        if (root->isLeaf()) {
            std::uint64_t bitIndex = 0;
            while (reader.hasMoreBits()) {
                const auto bit = reader.readBit();
                if (!bit.has_value()) {
                    fail(DecompressError::CorruptData, "Unexpected end of bit stream.");
                }
                if (bit.value()) {
                    fail(DecompressError::CorruptData,
                         "Invalid bit in single-symbol data at bit " +
                             std::to_string(bitIndex) + ".");
                }
                result.data.push_back(root->byte);
                ++bitIndex;
            }
        } else {
            const HuffmanNode* cursor = root;
            while (reader.hasMoreBits()) {
                const auto bit = reader.readBit();
                if (!bit.has_value()) {
                    fail(DecompressError::CorruptData, "Unexpected end of bit stream.");
                }
                cursor = bit.value() ? cursor->right : cursor->left;
                if (cursor == nullptr) {
                    fail(DecompressError::CorruptData, "Traversed null node in Huffman tree.");
                }
                if (cursor->isLeaf()) {
                    result.data.push_back(cursor->byte);
                    cursor = root;
                }
            }
            if (cursor != root) {
                fail(DecompressError::CorruptData,
                     "Compressed data ended in the middle of a Huffman code.");
            }
        }

        if (result.data.size() != h.originalSize) {
            fail(DecompressError::CorruptData,
                 "Decoded " + std::to_string(result.data.size()) +
                     " bytes but header expects " + std::to_string(h.originalSize) + ".");
        }
    }

    const std::uint32_t actual_crc = crc32(result.data);
    if (actual_crc != h.crc32) {
        fail(DecompressError::ChecksumMismatch,
             "CRC-32 checksum mismatch (file is corrupted).");
    }
    result.checksum_ok = true;
    return result;
}

std::vector<std::uint8_t> readWholeFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        fail(DecompressError::FileNotFound, "Cannot open file: " + path);
    }
    const std::ifstream::pos_type size = in.tellg();
    if (size < 0) {
        fail(DecompressError::ReadFailed, "Cannot determine size of: " + path);
    }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    in.seekg(0);
    if (!data.empty() &&
        !in.read(reinterpret_cast<char*>(data.data()),
                 static_cast<std::streamsize>(data.size()))) {
        fail(DecompressError::ReadFailed, "Failed while reading: " + path);
    }
    return data;
}

void writeWholeFile(const std::string& path,
                    const std::vector<std::uint8_t>& data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        fail(DecompressError::WriteFailed,
             "Cannot open output file for writing: " + path);
    }
    if (!data.empty() &&
        !out.write(reinterpret_cast<const char*>(data.data()),
                   static_cast<std::streamsize>(data.size()))) {
        fail(DecompressError::WriteFailed, "Failed while writing: " + path);
    }
    out.flush();
    if (!out) {
        fail(DecompressError::WriteFailed, "Failed while flushing: " + path);
    }
}

DecompressionStats decompressFile(const std::string& input_path,
                                  const std::string& output_path) {
    const auto start = std::chrono::steady_clock::now();
    const std::vector<std::uint8_t> compressed = readWholeFile(input_path);
    const DecompressionResult res = decompressBuffer(compressed);
    writeWholeFile(output_path, res.data);
    const auto end = std::chrono::steady_clock::now();

    DecompressionStats stats;
    stats.compressed_size = res.compressed_size;
    stats.restored_size = res.header.originalSize;
    stats.unique_symbols = static_cast<std::uint32_t>(res.header.entries.size());
    stats.crc32 = res.header.crc32;
    stats.checksum_ok = res.checksum_ok;
    stats.elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();
    return stats;
}

}  // namespace huffman
