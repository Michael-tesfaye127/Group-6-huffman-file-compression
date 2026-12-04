#include "huffman/bit_reader.hpp"
#include "huffman/bit_writer.hpp"
#include "huffman/code_generator.hpp"
#include "huffman/code_table.hpp"
#include "huffman/huffman_node.hpp"

#include <cstdint>
#include <iostream>
#include <memory>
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

bool testEmptyTreeGeneratesEmptyTable() {
    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(nullptr);
    EXPECT_TRUE(table.empty());
    EXPECT_EQ(table.size(), std::size_t{0});
    EXPECT_TRUE(!table.hasCode(0));
    EXPECT_TRUE(!table.findCode(0xFF).has_value());
    return true;
}

bool testSingleByteTreeEdgeCase() {
    huffman::HuffmanNode leafZero{0x00, 5, nullptr, nullptr};
    const huffman::CodeTable tableZero = huffman::HuffmanCodeGenerator::generate(&leafZero);
    EXPECT_EQ(tableZero.size(), std::size_t{1});
    EXPECT_TRUE(tableZero.hasCode(0x00));
    EXPECT_EQ(tableZero.getCode(0x00), std::string("0"));

    huffman::HuffmanNode leafHigh{0xFF, 1, nullptr, nullptr};
    const huffman::CodeTable tableHigh = huffman::HuffmanCodeGenerator::generate(&leafHigh);
    EXPECT_EQ(tableHigh.size(), std::size_t{1});
    EXPECT_EQ(tableHigh.getCode(0xFF), std::string("0"));
    return true;
}

bool testMultiSymbolTreeCodeGeneration() {
    // Tree:
    //        root
    //       /    \
    //    0x00    n1
    //           /  \
    //        0x7F  n2
    //             /  \
    //          0x80  0xFF
    huffman::HuffmanNode leafA{0x00, 10, nullptr, nullptr};
    huffman::HuffmanNode leafB{0x7F, 5, nullptr, nullptr};
    huffman::HuffmanNode leafC{0x80, 2, nullptr, nullptr};
    huffman::HuffmanNode leafD{0xFF, 1, nullptr, nullptr};

    huffman::HuffmanNode n2{0, 3, &leafC, &leafD};
    huffman::HuffmanNode n1{0, 8, &leafB, &n2};
    huffman::HuffmanNode root{0, 18, &leafA, &n1};

    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(&root);
    EXPECT_EQ(table.size(), std::size_t{4});
    EXPECT_EQ(table.getCode(0x00), std::string("0"));
    EXPECT_EQ(table.getCode(0x7F), std::string("10"));
    EXPECT_EQ(table.getCode(0x80), std::string("110"));
    EXPECT_EQ(table.getCode(0xFF), std::string("111"));
    EXPECT_TRUE(!table.hasCode('A'));
    return true;
}

bool testSkewed256SymbolTreeLongCodes() {
    // Build a maximally skewed tree of 256 symbols (codes up to 255 bits long).
    std::vector<std::unique_ptr<huffman::HuffmanNode>> ownedNodes;
    ownedNodes.reserve(512);

    auto makeNode = [&](std::uint8_t byte,
                        huffman::HuffmanNode* left,
                        huffman::HuffmanNode* right) -> huffman::HuffmanNode* {
        ownedNodes.push_back(std::make_unique<huffman::HuffmanNode>(
            huffman::HuffmanNode{byte, 1, left, right}));
        return ownedNodes.back().get();
    };

    huffman::HuffmanNode* current = makeNode(255, nullptr, nullptr);
    for (int b = 254; b >= 0; --b) {
        huffman::HuffmanNode* leaf = makeNode(static_cast<std::uint8_t>(b), nullptr, nullptr);
        current = makeNode(0, leaf, current);
    }

    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(current);
    EXPECT_EQ(table.size(), std::size_t{256});
    EXPECT_EQ(table.getCode(0), std::string("0"));
    EXPECT_EQ(table.getCode(1), std::string("10"));
    EXPECT_EQ(table.getCode(254), std::string(254, '1') + "0");
    EXPECT_EQ(table.getCode(255), std::string(255, '1'));
    return true;
}

bool testCodeTableValidationAndErrors() {
    huffman::CodeTable table;
    EXPECT_THROW(table.setCode('A', ""), std::invalid_argument);
    EXPECT_THROW(table.setCode('A', "012"), std::invalid_argument);
    EXPECT_THROW(table.getCode('A'), std::out_of_range);

    table.setCode('A', "01");
    EXPECT_TRUE(table.hasCode('A'));
    EXPECT_EQ(table.getCode('A'), std::string("01"));
    EXPECT_EQ(table.findCode('A').value(), std::string_view("01"));

    table.setCode('A', "101");
    EXPECT_EQ(table.size(), std::size_t{1});
    EXPECT_EQ(table.getCode('A'), std::string("101"));

    table.clear();
    EXPECT_TRUE(table.empty());
    EXPECT_EQ(table.size(), std::size_t{0});
    return true;
}

bool testBitWriterAndReaderEmptyInput() {
    std::ostringstream out(std::ios::binary);
    huffman::BitWriter writer(out);
    const std::uint8_t padding = writer.flush();
    EXPECT_EQ(padding, std::uint8_t{0});
    EXPECT_EQ(writer.totalBitsWritten(), std::size_t{0});
    EXPECT_EQ(writer.totalBytesWritten(), std::size_t{0});
    EXPECT_TRUE(out.str().empty());

    std::istringstream in(out.str(), std::ios::binary);
    huffman::BitReader reader(in, padding);
    EXPECT_TRUE(!reader.hasMoreBits());
    EXPECT_TRUE(!reader.readBit().has_value());
    bool bit = false;
    EXPECT_TRUE(!reader.readBit(bit));
    EXPECT_EQ(reader.totalBitsRead(), std::size_t{0});
    return true;
}

bool testIncompleteFinalByteAllPaddingCounts() {
    for (std::size_t bitLen = 1; bitLen <= 16; ++bitLen) {
        std::string pattern;
        pattern.reserve(bitLen);
        for (std::size_t i = 0; i < bitLen; ++i) {
            pattern.push_back((i % 3 == 0) ? '1' : '0');
        }

        std::ostringstream out(std::ios::binary);
        huffman::BitWriter writer(out);
        writer.writeCode(pattern);
        const std::uint8_t padding = writer.flush();

        const std::uint8_t expectedPadding =
            static_cast<std::uint8_t>((8U - (bitLen % 8U)) % 8U);
        EXPECT_EQ(padding, expectedPadding);
        EXPECT_EQ(writer.totalBitsWritten(), bitLen);

        std::istringstream in(out.str(), std::ios::binary);
        huffman::BitReader reader(in, padding);
        std::string decoded;
        while (reader.hasMoreBits()) {
            const auto bit = reader.readBit();
            EXPECT_TRUE(bit.has_value());
            decoded.push_back(bit.value() ? '1' : '0');
        }

        EXPECT_EQ(decoded, pattern);
        EXPECT_EQ(reader.totalBitsRead(), bitLen);
        EXPECT_TRUE(!reader.readBit().has_value());
    }
    return true;
}

bool testBinaryBytesAndMultiBitOperations() {
    std::vector<std::uint8_t> allBytes;
    allBytes.reserve(256);
    for (int i = 0; i < 256; ++i) {
        allBytes.push_back(static_cast<std::uint8_t>(i));
    }

    std::ostringstream out(std::ios::binary);
    huffman::BitWriter writer(out);
    for (std::uint8_t b : allBytes) {
        writer.writeByte(b);
    }
    writer.writeBits(0b10110ULL, 5);
    const std::uint8_t padding = writer.flush();
    EXPECT_EQ(padding, std::uint8_t{3});
    EXPECT_EQ(writer.totalBitsWritten(), std::size_t{256 * 8 + 5});
    EXPECT_EQ(writer.totalBytesWritten(), std::size_t{257});

    std::istringstream in(out.str(), std::ios::binary);
    huffman::BitReader reader(in, padding);
    for (std::uint8_t expected : allBytes) {
        const auto actual = reader.readByte();
        EXPECT_TRUE(actual.has_value());
        EXPECT_EQ(actual.value(), expected);
    }

    const auto tail = reader.readBits(5);
    EXPECT_TRUE(tail.has_value());
    EXPECT_EQ(tail.value(), std::uint64_t{0b10110ULL});
    EXPECT_TRUE(!reader.hasMoreBits());
    return true;
}

bool testWriterAndReaderErrorHandling() {
    std::ostringstream out(std::ios::binary);
    huffman::BitWriter writer(out);
    EXPECT_THROW(writer.writeBits(0, 65), std::invalid_argument);
    EXPECT_THROW(writer.writeCode("01x"), std::invalid_argument);

    writer.writeBit(true);
    EXPECT_EQ(writer.flush(), std::uint8_t{7});
    EXPECT_EQ(writer.flush(), std::uint8_t{7});  // Idempotent
    EXPECT_THROW(writer.writeBit(false), std::logic_error);
    EXPECT_THROW(writer.writeCode("0"), std::logic_error);

    std::istringstream emptyIn("", std::ios::binary);
    EXPECT_THROW(huffman::BitReader(emptyIn, 1), std::invalid_argument);

    std::istringstream oneByteIn(std::string(1, '\x80'), std::ios::binary);
    EXPECT_THROW(huffman::BitReader(oneByteIn, 8), std::invalid_argument);

    std::istringstream validIn(std::string(1, '\x80'), std::ios::binary);
    huffman::BitReader reader(validIn, 7);
    EXPECT_THROW(reader.readBits(65), std::invalid_argument);
    return true;
}

bool testEndToEndTreeEncodingAndBitDecoding() {
    // Construct a small Huffman tree for 4 binary bytes: 0x00, 0x0A, 0x7F, 0xFF.
    huffman::HuffmanNode n00{0x00, 10, nullptr, nullptr};
    huffman::HuffmanNode n0A{0x0A, 6, nullptr, nullptr};
    huffman::HuffmanNode n7F{0x7F, 3, nullptr, nullptr};
    huffman::HuffmanNode nFF{0xFF, 2, nullptr, nullptr};

    huffman::HuffmanNode rightSub{0, 5, &n7F, &nFF};
    huffman::HuffmanNode rightBranch{0, 11, &n0A, &rightSub};
    huffman::HuffmanNode root{0, 21, &n00, &rightBranch};

    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(&root);
    const std::vector<std::uint8_t> payload = {
        0x00, 0xFF, 0x0A, 0x00, 0x7F, 0xFF, 0x00, 0x0A, 0x7F
    };

    std::ostringstream compressed(std::ios::binary);
    huffman::BitWriter writer(compressed);
    for (std::uint8_t byte : payload) {
        writer.writeCode(table.getCode(byte));
    }
    const std::uint8_t padding = writer.flush();

    std::istringstream in(compressed.str(), std::ios::binary);
    huffman::BitReader reader(in, padding);

    std::vector<std::uint8_t> decoded;
    const huffman::HuffmanNode* cursor = &root;
    while (reader.hasMoreBits()) {
        const auto bit = reader.readBit();
        EXPECT_TRUE(bit.has_value());
        cursor = bit.value() ? cursor->right : cursor->left;
        EXPECT_TRUE(cursor != nullptr);
        if (cursor->isLeaf()) {
            decoded.push_back(cursor->byte);
            cursor = &root;
        }
    }

    EXPECT_EQ(cursor, &root);  // No partial codeword left over
    EXPECT_EQ(decoded, payload);
    return true;
}

}  // namespace

int main() {
    runTest("EmptyTreeGeneratesEmptyTable", testEmptyTreeGeneratesEmptyTable);
    runTest("SingleByteTreeEdgeCase", testSingleByteTreeEdgeCase);
    runTest("MultiSymbolTreeCodeGeneration", testMultiSymbolTreeCodeGeneration);
    runTest("Skewed256SymbolTreeLongCodes", testSkewed256SymbolTreeLongCodes);
    runTest("CodeTableValidationAndErrors", testCodeTableValidationAndErrors);
    runTest("BitWriterAndReaderEmptyInput", testBitWriterAndReaderEmptyInput);
    runTest("IncompleteFinalByteAllPaddingCounts", testIncompleteFinalByteAllPaddingCounts);
    runTest("BinaryBytesAndMultiBitOperations", testBinaryBytesAndMultiBitOperations);
    runTest("WriterAndReaderErrorHandling", testWriterAndReaderErrorHandling);
    runTest("EndToEndTreeEncodingAndBitDecoding", testEndToEndTreeEncodingAndBitDecoding);

    std::cout << "\nSummary: " << (gTestsRun - gTestsFailed) << "/" << gTestsRun
              << " tests passed.\n";
    return gTestsFailed == 0 ? 0 : 1;
}
