#include "huffman/bit_reader.hpp"
#include "huffman/code_generator.hpp"
#include "huffman/code_table.hpp"
#include "huffman/compressor.hpp"
#include "huffman/file_format.hpp"
#include "huffman/huffman_node.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int gTestsRun = 0;
int gTestsFailed = 0;

#define EXPECT_TRUE(cond)                                                                      \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__                              \
                      << " Expected true: " << #cond << "\n";                                  \
            return false;                                                                      \
        }                                                                                      \
    } while (false)

#define EXPECT_EQ(a, b)                                                                        \
    do {                                                                                       \
        if (!((a) == (b))) {                                                                   \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__                              \
                      << " Expected equality: " << #a << " == " << #b << "\n";                 \
            return false;                                                                      \
        }                                                                                      \
    } while (false)

#define EXPECT_NEAR(a, b, eps)                                                                 \
    do {                                                                                       \
        if (std::fabs((a) - (b)) > (eps)) {                                                    \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__                              \
                      << " Expected " << (a) << " near " << (b) << "\n";                       \
            return false;                                                                      \
        }                                                                                      \
    } while (false)

#define EXPECT_THROW(expr, excType)                                                            \
    do {                                                                                       \
        bool caught = false;                                                                   \
        try {                                                                                  \
            expr;                                                                              \
        } catch (const excType&) {                                                             \
            caught = true;                                                                     \
        } catch (...) {                                                                        \
        }                                                                                      \
        if (!caught) {                                                                         \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__                              \
                      << " Expected exception " << #excType << " from: " << #expr << "\n";     \
            return false;                                                                      \
        }                                                                                      \
    } while (false)

void runTest(const char* name, bool (*fn)()) {
    ++gTestsRun;
    if (fn()) {
        std::cout << "[PASS] " << name << "\n";
    } else {
        ++gTestsFailed;
        std::cout << "[FAIL] " << name << "\n";
    }
}

std::uint16_t readUint16LE(const std::string& bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(
        static_cast<std::uint8_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(static_cast<std::uint8_t>(bytes[offset + 1U])) << 8U));
}

std::uint64_t readUint64LE(const std::string& bytes, std::size_t offset) {
    std::uint64_t value = 0ULL;
    for (std::size_t i = 0U; i < 8U; ++i) {
        value |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(bytes[offset + i]))
                 << (i * 8U);
    }
    return value;
}

std::array<std::uint64_t, 256> countBytes(const std::string& data) {
    std::array<std::uint64_t, 256> freqs{};
    for (unsigned char ch : data) {
        ++freqs[ch];
    }
    return freqs;
}

bool testEmptyStreamCompression() {
    std::istringstream in("", std::ios::binary);
    std::ostringstream out(std::ios::binary);
    const std::array<std::uint64_t, 256> freqs{};

    const huffman::CompressionStats stats =
        huffman::Compressor::compressStream(in, out, freqs, nullptr);

    const std::string output = out.str();
    EXPECT_EQ(output.size(), huffman::CompressedFileHeader::kFixedHeaderSize);
    EXPECT_EQ(output[0], 'H');
    EXPECT_EQ(output[1], 'U');
    EXPECT_EQ(output[2], 'F');
    EXPECT_EQ(output[3], '6');
    EXPECT_EQ(static_cast<std::uint8_t>(output[4]), huffman::CompressedFileHeader::kFormatVersion);
    EXPECT_EQ(static_cast<std::uint8_t>(output[5]), std::uint8_t{0});
    EXPECT_EQ(readUint16LE(output, 6U), std::uint16_t{0});
    EXPECT_EQ(readUint64LE(output, 8U), std::uint64_t{0});

    EXPECT_EQ(stats.originalSizeBytes, std::uint64_t{0});
    EXPECT_EQ(stats.headerSizeBytes, std::uint64_t{28});
    EXPECT_EQ(stats.payloadSizeBytes, std::uint64_t{0});
    EXPECT_EQ(stats.compressedSizeBytes, std::uint64_t{28});
    EXPECT_EQ(stats.encodedBits, std::uint64_t{0});
    EXPECT_EQ(stats.paddingBits, std::uint8_t{0});
    EXPECT_NEAR(stats.compressionRatio, 0.0, 1e-9);
    EXPECT_NEAR(stats.spaceSavedPercent, 0.0, 1e-9);
    EXPECT_TRUE(stats.executionTimeMs >= 0.0);
    return true;
}

bool testSingleUniqueByteCompressionAndPadding() {
    const std::string inputData(7U, 'A');
    const auto freqs = countBytes(inputData);
    huffman::HuffmanNode leaf{'A', 7U, nullptr, nullptr};

    std::istringstream in(inputData, std::ios::binary);
    std::ostringstream out(std::ios::binary);

    const huffman::CompressionStats stats =
        huffman::Compressor::compressStream(in, out, freqs, &leaf);

    const std::string output = out.str();
    const std::size_t expectedHeaderSize = 28U + 1U * 9U;
    EXPECT_EQ(output.size(), expectedHeaderSize + 1U);
    EXPECT_EQ(static_cast<std::uint8_t>(output[5]), std::uint8_t{1});  // 7 bits -> 1 padding bit
    EXPECT_EQ(readUint16LE(output, 6U), std::uint16_t{1});
    EXPECT_EQ(readUint64LE(output, 8U), std::uint64_t{7});
    EXPECT_EQ(readUint64LE(output, 16U), std::uint64_t{7});
    EXPECT_EQ(static_cast<std::uint8_t>(output[28]), static_cast<std::uint8_t>('A'));
    EXPECT_EQ(readUint64LE(output, 29U), std::uint64_t{7});

    EXPECT_EQ(stats.originalSizeBytes, std::uint64_t{7});
    EXPECT_EQ(stats.headerSizeBytes, std::uint64_t{expectedHeaderSize});
    EXPECT_EQ(stats.payloadSizeBytes, std::uint64_t{1});
    EXPECT_EQ(stats.encodedBits, std::uint64_t{7});
    EXPECT_EQ(stats.paddingBits, std::uint8_t{1});

    // Verify payload bits with BitReader: 7 zero-bits.
    std::istringstream payloadStream(output.substr(expectedHeaderSize), std::ios::binary);
    huffman::BitReader reader(payloadStream, stats.paddingBits);
    for (int i = 0; i < 7; ++i) {
        const auto bit = reader.readBit();
        EXPECT_TRUE(bit.has_value());
        EXPECT_EQ(bit.value(), false);
    }
    EXPECT_TRUE(!reader.readBit().has_value());
    return true;
}

bool testTextFileCompressionEndToEndAndStats() {
    // Construct repeated text using 4 distinct symbols: 'a', 'b', 'c', 'd'
    std::string original;
    for (int i = 0; i < 60; ++i) {
        original += "aaaaabbbccd";  // 11 bytes * 60 = 660 bytes
    }
    const auto freqs = countBytes(original);

    // Build Huffman tree for {'a': 300, 'b': 180, 'c': 120, 'd': 60}:
    // 'a' -> "0", 'b' -> "10", 'c' -> "110", 'd' -> "111"
    huffman::HuffmanNode leafA{'a', static_cast<std::size_t>(freqs['a']), nullptr, nullptr};
    huffman::HuffmanNode leafB{'b', static_cast<std::size_t>(freqs['b']), nullptr, nullptr};
    huffman::HuffmanNode leafC{'c', static_cast<std::size_t>(freqs['c']), nullptr, nullptr};
    huffman::HuffmanNode leafD{'d', static_cast<std::size_t>(freqs['d']), nullptr, nullptr};
    huffman::HuffmanNode nCD{0, leafC.frequency + leafD.frequency, &leafC, &leafD};
    huffman::HuffmanNode nBCD{0, leafB.frequency + nCD.frequency, &leafB, &nCD};
    huffman::HuffmanNode root{0, leafA.frequency + nBCD.frequency, &leafA, &nBCD};

    const std::string inPath = "test_m5_text_input.tmp";
    const std::string outPath = "test_m5_text_output.huf";
    {
        std::ofstream f(inPath, std::ios::binary | std::ios::trunc);
        f.write(original.data(), static_cast<std::streamsize>(original.size()));
    }

    const huffman::CompressionStats stats =
        huffman::Compressor::compressFile(inPath, outPath, freqs, &root);

    std::ifstream compressedIn(outPath, std::ios::binary);
    EXPECT_TRUE(compressedIn.is_open());
    std::ostringstream rawOut;
    rawOut << compressedIn.rdbuf();
    compressedIn.close();
    const std::string compressedBytes = rawOut.str();

    std::remove(inPath.c_str());
    std::remove(outPath.c_str());

    // Expected encoded bits per 11-byte block: 5*1 + 3*2 + 2*3 + 1*3 = 20 bits -> 1200 bits = 150 bytes.
    const std::uint64_t expectedHeaderSize = 28U + 4U * 9U;
    EXPECT_EQ(stats.originalSizeBytes, std::uint64_t{660});
    EXPECT_EQ(stats.headerSizeBytes, expectedHeaderSize);
    EXPECT_EQ(stats.encodedBits, std::uint64_t{1200});
    EXPECT_EQ(stats.payloadSizeBytes, std::uint64_t{150});
    EXPECT_EQ(stats.paddingBits, std::uint8_t{0});
    EXPECT_EQ(stats.compressedSizeBytes, expectedHeaderSize + 150U);
    EXPECT_EQ(compressedBytes.size(), static_cast<std::size_t>(stats.compressedSizeBytes));
    EXPECT_TRUE(stats.compressedSizeBytes < stats.originalSizeBytes);
    EXPECT_NEAR(stats.compressionRatio, 214.0 / 660.0, 1e-9);
    EXPECT_NEAR(stats.spaceSavedPercent, (1.0 - 214.0 / 660.0) * 100.0, 1e-7);

    // Verify compressed bits match CodeTable exactly.
    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(&root);
    std::string expectedBits;
    expectedBits.reserve(1200U);
    for (unsigned char ch : original) {
        expectedBits += table.getCode(ch);
    }

    std::istringstream payloadStream(compressedBytes.substr(expectedHeaderSize), std::ios::binary);
    huffman::BitReader reader(payloadStream, stats.paddingBits);
    std::string actualBits;
    actualBits.reserve(1200U);
    bool bit = false;
    while (reader.readBit(bit)) {
        actualBits.push_back(bit ? '1' : '0');
    }
    EXPECT_EQ(actualBits, expectedBits);
    return true;
}

bool testBinaryBytesPreservation() {
    // Include NUL, LF, CR, Ctrl+Z (0x1A), and 0xFF to verify binary-safe handling.
    const std::vector<std::uint8_t> raw = {0x00, 0x0A, 0x0D, 0x1A, 0xFF, 0x00, 0xFF, 0x00};
    const std::string binaryData(reinterpret_cast<const char*>(raw.data()), raw.size());
    const auto freqs = countBytes(binaryData);

    huffman::CodeTable table;
    table.setCode(0x00, "0");
    table.setCode(0xFF, "10");
    table.setCode(0x0A, "110");
    table.setCode(0x0D, "1110");
    table.setCode(0x1A, "1111");

    const std::string inPath = "test_m5_bin_input.tmp";
    const std::string outPath = "test_m5_bin_output.huf";
    {
        std::ofstream f(inPath, std::ios::binary | std::ios::trunc);
        f.write(binaryData.data(), static_cast<std::streamsize>(binaryData.size()));
    }

    const huffman::CompressionStats stats =
        huffman::Compressor::compressFile(inPath, outPath, freqs, table);

    std::ifstream compressedIn(outPath, std::ios::binary);
    std::ostringstream rawOut;
    rawOut << compressedIn.rdbuf();
    compressedIn.close();
    const std::string compressedBytes = rawOut.str();

    std::remove(inPath.c_str());
    std::remove(outPath.c_str());

    // Bits: 0 (1) + 110 (3) + 1110 (4) + 1111 (4) + 10 (2) + 0 (1) + 10 (2) + 0 (1) = 18 bits -> 3 bytes, padding 6
    EXPECT_EQ(stats.originalSizeBytes, std::uint64_t{8});
    EXPECT_EQ(stats.encodedBits, std::uint64_t{18});
    EXPECT_EQ(stats.payloadSizeBytes, std::uint64_t{3});
    EXPECT_EQ(stats.paddingBits, std::uint8_t{6});
    EXPECT_EQ(readUint16LE(compressedBytes, 6U), std::uint16_t{5});
    EXPECT_EQ(static_cast<std::uint8_t>(compressedBytes[5]), std::uint8_t{6});

    std::istringstream payloadStream(compressedBytes.substr(stats.headerSizeBytes), std::ios::binary);
    huffman::BitReader reader(payloadStream, stats.paddingBits);
    std::string actualBits;
    bool bit = false;
    while (reader.readBit(bit)) {
        actualBits.push_back(bit ? '1' : '0');
    }
    EXPECT_EQ(actualBits, std::string("011011101111100100"));
    return true;
}

bool testValidationAndErrorCases() {
    std::array<std::uint64_t, 256> freqs{};
    freqs['x'] = 3U;
    huffman::CodeTable emptyTable;

    std::istringstream in("xxx", std::ios::binary);
    std::ostringstream out(std::ios::binary);
    EXPECT_THROW(huffman::Compressor::compressStream(in, out, freqs, emptyTable),
                 std::invalid_argument);

    huffman::CodeTable validTable;
    validTable.setCode('x', "0");
    std::istringstream shortIn("xx", std::ios::binary);
    std::ostringstream out2(std::ios::binary);
    EXPECT_THROW(huffman::Compressor::compressStream(shortIn, out2, freqs, validTable),
                 std::runtime_error);

    EXPECT_THROW(huffman::Compressor::compressFile("does_not_exist_m5.bin",
                                                   "unused_m5.huf",
                                                   freqs,
                                                   validTable),
                 std::runtime_error);

    EXPECT_THROW(huffman::CompressedFileHeader::fromFrequencies(freqs, 8U),
                 std::invalid_argument);
    return true;
}

}  // namespace

int main() {
    runTest("testEmptyStreamCompression", testEmptyStreamCompression);
    runTest("testSingleUniqueByteCompressionAndPadding", testSingleUniqueByteCompressionAndPadding);
    runTest("testTextFileCompressionEndToEndAndStats", testTextFileCompressionEndToEndAndStats);
    runTest("testBinaryBytesPreservation", testBinaryBytesPreservation);
    runTest("testValidationAndErrorCases", testValidationAndErrorCases);

    std::cout << "\nSummary: " << (gTestsRun - gTestsFailed) << "/" << gTestsRun
              << " tests passed.\n";
    return (gTestsFailed == 0) ? 0 : 1;
}
