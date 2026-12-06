// decompressor.cpp
// Member 6 (Tsion Birhanu): header validation, tree reconstruction,
// decoding, file restoration.

#include "decompressor.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <limits>
#include <queue>
#include <sstream>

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
    for (int i = 3; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

std::uint64_t readU64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    for (int i = 7; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

}  // namespace

// ------------------------------------------------------------ tree rebuild

DecodeTree rebuildTree(const std::vector<FrequencyEntry>& table) {
    DecodeTree tree;
    if (table.empty()) return tree;

    tree.nodes.reserve(table.size() * 2);
    for (const FrequencyEntry& e : table) {
        DecodeNode leaf;
        leaf.frequency = e.frequency;
        leaf.symbol = e.symbol;
        leaf.min_symbol = e.symbol;
        tree.nodes.push_back(leaf);
    }

    // Min-heap by (frequency, min_symbol). Must match the compressor.
    auto greater = [&tree](std::int32_t a, std::int32_t b) {
        const DecodeNode& x = tree.nodes[static_cast<std::size_t>(a)];
        const DecodeNode& y = tree.nodes[static_cast<std::size_t>(b)];
        if (x.frequency != y.frequency) return x.frequency > y.frequency;
        return x.min_symbol > y.min_symbol;
    };
    std::priority_queue<std::int32_t, std::vector<std::int32_t>,
                        decltype(greater)> heap(greater);
    for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
        heap.push(static_cast<std::int32_t>(i));
    }

    while (heap.size() > 1) {
        const std::int32_t a = heap.top(); heap.pop();
        const std::int32_t b = heap.top(); heap.pop();
        const DecodeNode& na = tree.nodes[static_cast<std::size_t>(a)];
        const DecodeNode& nb = tree.nodes[static_cast<std::size_t>(b)];
        DecodeNode parent;
        // Frequencies were validated to sum to original_size, so no overflow.
        parent.frequency = na.frequency + nb.frequency;
        parent.left = a;
        parent.right = b;
        parent.min_symbol = na.min_symbol < nb.min_symbol ? na.min_symbol
                                                          : nb.min_symbol;
        tree.nodes.push_back(parent);
        heap.push(static_cast<std::int32_t>(tree.nodes.size() - 1));
    }
    tree.root = heap.top();
    return tree;
}

std::vector<std::uint32_t> codeLengths(const DecodeTree& tree) {
    std::vector<std::uint32_t> lengths(256, 0);
    if (tree.root < 0) return lengths;

    const DecodeNode& root = tree.nodes[static_cast<std::size_t>(tree.root)];
    if (root.isLeaf()) {           // single distinct symbol
        lengths[root.symbol] = 1;
        return lengths;
    }
    // Iterative DFS (no recursion -> no stack overflow on deep trees).
    std::vector<std::pair<std::int32_t, std::uint32_t>> stack;
    stack.emplace_back(tree.root, 0);
    while (!stack.empty()) {
        auto [index, depth] = stack.back();
        stack.pop_back();
        const DecodeNode& n = tree.nodes[static_cast<std::size_t>(index)];
        if (n.isLeaf()) {
            lengths[n.symbol] = depth;
        } else {
            stack.emplace_back(n.left, depth + 1);
            stack.emplace_back(n.right, depth + 1);
        }
    }
    return lengths;
}

// ---------------------------------------------------------- header reading

CompressedHeader parseHeader(const std::vector<std::uint8_t>& file) {
    if (file.size() < kFixedHeaderSize) {
        fail(DecompressError::TooSmall,
             "File is too small to be a Huffman compressed file (" +
                 std::to_string(file.size()) + " bytes).");
    }
    const std::uint8_t* p = file.data();
    for (std::size_t i = 0; i < kMagic.size(); ++i) {
        if (p[i] != kMagic[i]) {
            fail(DecompressError::BadMagic,
                 "Not a Huffman compressed file (bad magic number).");
        }
    }

    CompressedHeader h;
    h.version = p[4];
    if (h.version != kFormatVersion) {
        fail(DecompressError::UnsupportedVersion,
             "Unsupported format version " + std::to_string(h.version) + ".");
    }
    if (p[5] != 0) {
        fail(DecompressError::CorruptHeader, "Reserved header byte is not 0.");
    }

    const std::uint16_t symbol_count = readU16(p + 6);
    h.original_size = readU64(p + 8);
    h.encoded_bits = readU64(p + 16);
    h.crc32 = readU32(p + 24);

    if (symbol_count > kMaxSymbols) {
        fail(DecompressError::CorruptHeader,
             "Symbol count " + std::to_string(symbol_count) + " exceeds 256.");
    }
    const std::size_t table_bytes =
        static_cast<std::size_t>(symbol_count) * kTableEntrySize;
    if (file.size() < kFixedHeaderSize + table_bytes) {
        fail(DecompressError::TruncatedData,
             "File ends inside the frequency table.");
    }

    // Empty-file consistency.
    if (h.original_size == 0 || symbol_count == 0) {
        if (h.original_size != 0 || symbol_count != 0 || h.encoded_bits != 0) {
            fail(DecompressError::CorruptHeader,
                 "Inconsistent header for an empty file.");
        }
    }

    h.table.reserve(symbol_count);
    std::uint64_t total = 0;
    const std::uint8_t* t = p + kFixedHeaderSize;
    for (std::uint16_t i = 0; i < symbol_count; ++i, t += kTableEntrySize) {
        FrequencyEntry e;
        e.symbol = t[0];
        e.frequency = readU64(t + 1);
        if (e.frequency == 0) {
            fail(DecompressError::CorruptHeader,
                 "Frequency table contains a zero frequency.");
        }
        if (!h.table.empty() && e.symbol <= h.table.back().symbol) {
            fail(DecompressError::CorruptHeader,
                 "Frequency table symbols are duplicated or not ascending.");
        }
        if (e.frequency > std::numeric_limits<std::uint64_t>::max() - total) {
            fail(DecompressError::CorruptHeader, "Frequency sum overflows.");
        }
        total += e.frequency;
        h.table.push_back(e);
    }
    if (total != h.original_size) {
        fail(DecompressError::CorruptHeader,
             "Frequencies sum to " + std::to_string(total) +
                 " but original size is " + std::to_string(h.original_size) +
                 ".");
    }
    return h;
}

// ---------------------------------------------------------- decompression

DecompressionResult decompressBuffer(const std::vector<std::uint8_t>& file) {
    DecompressionResult result;
    result.compressed_size = file.size();
    result.header = parseHeader(file);
    const CompressedHeader& h = result.header;

    // Rebuild tree and check that encoded_bits is exactly what this tree
    // would produce for these frequencies. Catches most header tampering.
    const DecodeTree tree = rebuildTree(h.table);
    const std::vector<std::uint32_t> lengths = codeLengths(tree);
    std::uint64_t expected_bits = 0;
    for (const FrequencyEntry& e : h.table) {
        const std::uint64_t len = lengths[e.symbol];
        if (e.frequency > (std::numeric_limits<std::uint64_t>::max() -
                           expected_bits) / len) {
            fail(DecompressError::CorruptHeader, "Encoded bit count overflows.");
        }
        expected_bits += e.frequency * len;
    }
    if (expected_bits != h.encoded_bits) {
        fail(DecompressError::CorruptHeader,
             "Header says " + std::to_string(h.encoded_bits) +
                 " encoded bits but the frequency table implies " +
                 std::to_string(expected_bits) + ".");
    }

    // Payload size must match exactly.
    const std::size_t header_size = h.sizeInBytes();
    const std::uint64_t payload_bytes = file.size() - header_size;
    const std::uint64_t needed_bytes =
        h.encoded_bits / 8 + (h.encoded_bits % 8 ? 1 : 0);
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

    // Padding bits in the final byte must be zero.
    const unsigned padding = static_cast<unsigned>((8 - h.encoded_bits % 8) % 8);
    if (padding != 0) {
        const std::uint8_t mask =
            static_cast<std::uint8_t>((1U << padding) - 1U);
        if ((payload[needed_bytes - 1] & mask) != 0) {
            fail(DecompressError::CorruptData, "Padding bits are not zero.");
        }
    }

    // Decode.
    result.data.resize(static_cast<std::size_t>(h.original_size));
    if (h.original_size > 0) {
        const DecodeNode& root = tree.nodes[static_cast<std::size_t>(tree.root)];
        if (root.isLeaf()) {
            // One distinct symbol: every bit must be '0' (one per byte).
            for (std::uint64_t i = 0; i < h.encoded_bits; ++i) {
                if ((payload[i >> 3] >> (7 - (i & 7))) & 1U) {
                    fail(DecompressError::CorruptData,
                         "Invalid bit in single-symbol data at bit " +
                             std::to_string(i) + ".");
                }
            }
            std::fill(result.data.begin(), result.data.end(), root.symbol);
        } else {
            const DecodeNode* nodes = tree.nodes.data();
            std::uint64_t bit = 0;
            for (std::uint64_t out = 0; out < h.original_size; ++out) {
                std::int32_t cur = tree.root;
                while (!nodes[cur].isLeaf()) {
                    if (bit >= h.encoded_bits) {
                        fail(DecompressError::CorruptData,
                             "Compressed data ended in the middle of a code "
                             "(byte " + std::to_string(out) + ").");
                    }
                    const unsigned b = (payload[bit >> 3] >> (7 - (bit & 7))) & 1U;
                    cur = b ? nodes[cur].right : nodes[cur].left;
                    ++bit;
                }
                result.data[static_cast<std::size_t>(out)] = nodes[cur].symbol;
            }
            if (bit != h.encoded_bits) {
                fail(DecompressError::CorruptData,
                     "Decoded all bytes but " +
                         std::to_string(h.encoded_bits - bit) +
                         " encoded bits were left over.");
            }
        }
    }

    const std::uint32_t actual_crc = crc32(result.data);
    result.checksum_ok = (actual_crc == h.crc32);
    if (!result.checksum_ok) {
        std::ostringstream msg;
        msg << std::hex << "Checksum mismatch: stored 0x" << h.crc32
            << ", computed 0x" << actual_crc << ". The file is corrupted.";
        fail(DecompressError::ChecksumMismatch, msg.str());
    }
    return result;
}

// ------------------------------------------------------------ file helpers

std::vector<std::uint8_t> readWholeFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        fail(DecompressError::FileNotFound, "Cannot open file: " + path);
    }
    const std::streamoff size = in.tellg();
    if (size < 0) fail(DecompressError::ReadFailed, "Cannot read: " + path);
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    in.seekg(0);
    if (size > 0 &&
        !in.read(reinterpret_cast<char*>(data.data()), size)) {
        fail(DecompressError::ReadFailed, "Error while reading: " + path);
    }
    return data;
}

void writeWholeFile(const std::string& path,
                    const std::vector<std::uint8_t>& data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        fail(DecompressError::WriteFailed, "Cannot create output file: " + path);
    }
    if (!data.empty()) {
        out.write(reinterpret_cast<const char*>(data.data()),
                  static_cast<std::streamsize>(data.size()));
    }
    out.flush();
    if (!out) {
        fail(DecompressError::WriteFailed, "Error while writing: " + path);
    }
}

DecompressionStats decompressFile(const std::string& input_path,
                                  const std::string& output_path) {
    const auto start = std::chrono::steady_clock::now();

    const std::vector<std::uint8_t> file = readWholeFile(input_path);
    DecompressionResult r = decompressBuffer(file);
    writeWholeFile(output_path, r.data);

    const auto end = std::chrono::steady_clock::now();
    DecompressionStats s;
    s.compressed_size = r.compressed_size;
    s.restored_size = r.data.size();
    s.unique_symbols = static_cast<std::uint32_t>(r.header.table.size());
    s.crc32 = r.header.crc32;
    s.checksum_ok = r.checksum_ok;
    s.elapsed_ms =
        std::chrono::duration<double, std::milli>(end - start).count();
    return s;
}

}  // namespace huffman
