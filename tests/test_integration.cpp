#include "huffman/FrequencyAnalyzer.h"
#include "huffman/code_generator.hpp"
#include "huffman/compressor.hpp"
#include "huffman/crc32.hpp"
#include "huffman/decompressor.hpp"
#include "huffman/file_format.hpp"
#include "huffman/huffman_tree.hpp"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <random>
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

void runTest(const char* name, bool (*fn)()) {
    ++gTestsRun;
    if (fn()) {
        std::cout << "[PASS] " << name << "\n";
    } else {
        ++gTestsFailed;
        std::cout << "[FAIL] " << name << "\n";
    }
}

bool roundTripFile(const std::string& tag, const std::vector<std::uint8_t>& content) {
    const std::string inPath = "int_" + tag + "_in.bin";
    const std::string hufPath = "int_" + tag + ".huf";
    const std::string outPath = "int_" + tag + "_out.bin";

    {
        std::ofstream out(inPath, std::ios::binary | std::ios::trunc);
        if (!content.empty()) {
            out.write(reinterpret_cast<const char*>(content.data()),
                      static_cast<std::streamsize>(content.size()));
        }
    }

    const huffman::FrequencyResult freq = huffman::analyzeFile(inPath);
    const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freq.frequencies);
    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(tree.root());
    const huffman::CompressionStats compStats =
        huffman::Compressor::compressFile(inPath, hufPath, freq.frequencies, table);

    const huffman::DecompressionStats decompStats =
        huffman::decompressFile(hufPath, outPath);

    const huffman::VerificationResult ver = huffman::verifyFiles(inPath, outPath);
    const std::uint32_t expectedCrc = huffman::crc32(content);

    std::remove(inPath.c_str());
    std::remove(hufPath.c_str());
    std::remove(outPath.c_str());

    EXPECT_TRUE(ver.identical);
    EXPECT_TRUE(decompStats.checksum_ok);
    EXPECT_EQ(compStats.crc32, expectedCrc);
    EXPECT_EQ(decompStats.crc32, expectedCrc);
    EXPECT_EQ(decompStats.restored_size, static_cast<std::uint64_t>(content.size()));
    return true;
}

bool testNormalTextRoundTrip() {
    std::string text;
    for (int i = 0; i < 100; ++i) {
        text += "Group 6 Huffman Compression DAA Mini Project - Lossless Round-Trip Test!\n";
    }
    return roundTripFile("text", std::vector<std::uint8_t>(text.begin(), text.end()));
}

bool testEmptyFileRoundTrip() {
    return roundTripFile("empty", {});
}

bool testSingleSymbolFilesRoundTrip() {
    if (!roundTripFile("one_byte", {0x41})) {
        return false;
    }
    return roundTripFile("repeated_byte", std::vector<std::uint8_t>(4099, 0x5A));
}

bool testAll256ByteValuesRoundTrip() {
    std::vector<std::uint8_t> data;
    data.reserve(256 * 12);
    for (int rep = 0; rep < 12; ++rep) {
        for (int b = 0; b < 256; ++b) {
            data.push_back(static_cast<std::uint8_t>(b));
        }
    }
    return roundTripFile("all256", data);
}

bool testTieBreakingDeterminismRoundTrip() {
    // Frequencies: 'A'=1, 'B'=1 (merge to internal=2), 'C'=2, 'D'=2.
    // Tests that compression and decompression use identical (frequency, creation_order) ties.
    std::vector<std::uint8_t> data = {'A', 'B', 'C', 'C', 'D', 'D'};
    return roundTripFile("ties", data);
}

bool testLargeFileRoundTrip() {
    // 1 MB compressible + mixed binary data
    std::vector<std::uint8_t> data(1024U * 1024U);
    std::mt19937 rng(2026);
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<std::uint8_t>((i % 5 == 0) ? (rng() % 256) : ('A' + (rng() % 6)));
    }
    return roundTripFile("large_1mb", data);
}

bool testMalformedAndCorruptedFiles() {
    const std::string inPath = "int_corrupt_in.bin";
    const std::string hufPath = "int_corrupt.huf";
    const std::string outPath = "int_corrupt_out.bin";

    const std::string sample = "Huffman integrity verification test payload 1234567890!";
    {
        std::ofstream out(inPath, std::ios::binary | std::ios::trunc);
        out.write(sample.data(), static_cast<std::streamsize>(sample.size()));
    }

    const auto freq = huffman::analyzeFile(inPath);
    const auto tree = huffman::HuffmanTree::build(freq.frequencies);
    huffman::Compressor::compressFile(inPath, hufPath, freq.frequencies, tree.root());

    const std::vector<std::uint8_t> validHuf = huffman::readWholeFile(hufPath);
    std::remove(inPath.c_str());
    std::remove(hufPath.c_str());

    auto expectFail = [&](const std::vector<std::uint8_t>& bad, huffman::DecompressError expected) {
        try {
            huffman::decompressBuffer(bad);
            return false;
        } catch (const huffman::DecompressionException& ex) {
            return ex.code() == expected;
        }
    };

    // 1. Bad magic
    {
        auto b = validHuf;
        b[0] = 'X';
        EXPECT_TRUE(expectFail(b, huffman::DecompressError::BadMagic));
    }

    // 2. Truncated payload
    {
        auto b = validHuf;
        b.pop_back();
        EXPECT_TRUE(expectFail(b, huffman::DecompressError::TruncatedData));
    }

    // 3. Tampered CRC-32
    {
        auto b = validHuf;
        b[24] ^= 0x01U;
        EXPECT_TRUE(expectFail(b, huffman::DecompressError::ChecksumMismatch));
    }

    // 4. Payload bit flip
    {
        auto b = validHuf;
        b.back() ^= 0x80U;
        bool failed = false;
        try {
            huffman::decompressBuffer(b);
        } catch (const huffman::DecompressionException&) {
            failed = true;
        }
        EXPECT_TRUE(failed);
    }

    // 5. Corrupt file via decompressFile does not leave output file
    {
        auto b = validHuf;
        b[24] ^= 0xFFU;
        huffman::writeWholeFile(hufPath, b);
        bool threw = false;
        try {
            huffman::decompressFile(hufPath, outPath);
        } catch (const huffman::DecompressionException&) {
            threw = true;
        }
        std::remove(hufPath.c_str());
        std::ifstream check(outPath, std::ios::binary);
        EXPECT_TRUE(threw);
        EXPECT_TRUE(!check.is_open());
    }

    return true;
}

}  // namespace

int main() {
    runTest("NormalTextRoundTrip", testNormalTextRoundTrip);
    runTest("EmptyFileRoundTrip", testEmptyFileRoundTrip);
    runTest("SingleSymbolFilesRoundTrip", testSingleSymbolFilesRoundTrip);
    runTest("All256ByteValuesRoundTrip", testAll256ByteValuesRoundTrip);
    runTest("TieBreakingDeterminismRoundTrip", testTieBreakingDeterminismRoundTrip);
    runTest("Large1MBRoundTrip", testLargeFileRoundTrip);
    runTest("MalformedAndCorruptedFiles", testMalformedAndCorruptedFiles);

    std::cout << "\nIntegration Summary: " << (gTestsRun - gTestsFailed) << "/" << gTestsRun
              << " tests passed.\n";
    return gTestsFailed == 0 ? 0 : 1;
}
