#include "huffman/bit_reader.hpp"
#include "huffman/bit_writer.hpp"
#include "huffman/code_generator.hpp"
#include "huffman/code_table.hpp"
#include "huffman/huffman_node.hpp"
#include "huffman/huffman_tree.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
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

bool verifyPrefixFree(const huffman::CodeTable& table) {
    std::vector<std::string> codes;
    codes.reserve(table.size());
    for (std::size_t i = 0; i < huffman::CodeTable::kAlphabetSize; ++i) {
        const auto byte = static_cast<std::uint8_t>(i);
        if (table.hasCode(byte)) {
            codes.push_back(table.getCode(byte));
        }
    }
    for (std::size_t i = 0; i < codes.size(); ++i) {
        for (std::size_t j = 0; j < codes.size(); ++j) {
            if (i == j) {
                continue;
            }
            if (codes[j].size() >= codes[i].size() &&
                codes[j].compare(0, codes[i].size(), codes[i]) == 0) {
                return false;
            }
        }
    }
    return true;
}

bool testEmptyFrequenciesBuildsEmptyTree() {
    std::array<std::uint64_t, 256> freqs{};
    const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqs);

    EXPECT_TRUE(tree.empty());
    EXPECT_TRUE(tree.root() == nullptr);
    EXPECT_EQ(tree.nodeCount(), std::size_t{0});
    EXPECT_EQ(tree.leafCount(), std::size_t{0});
    EXPECT_EQ(tree.height(), std::size_t{0});
    EXPECT_EQ(tree.totalFrequency(), std::uint64_t{0});

    EXPECT_TRUE(tree.preOrderTraversal().empty());
    EXPECT_TRUE(tree.inOrderTraversal().empty());
    EXPECT_TRUE(tree.levelOrderTraversal().empty());

    const huffman::TreeVisualizationData vis = tree.getVisualizationData();
    EXPECT_TRUE(!vis.rootId.has_value());
    EXPECT_EQ(vis.totalNodes, std::size_t{0});
    EXPECT_EQ(vis.leafCount, std::size_t{0});
    EXPECT_EQ(vis.height, std::size_t{0});
    EXPECT_TRUE(vis.nodes.empty());
    EXPECT_TRUE(vis.edges.empty());

    EXPECT_EQ(tree.toVisualizationJson(),
              std::string("{\"rootId\":null,\"totalNodes\":0,\"leafCount\":0,\"height\":0,\"nodes\":[],\"edges\":[]}"));

    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(tree.root());
    EXPECT_TRUE(table.empty());
    return true;
}

bool testSingleUniqueByteTree() {
    for (std::uint8_t symbol : {std::uint8_t{0x00}, std::uint8_t{'Z'}, std::uint8_t{0xFF}}) {
        std::array<std::uint64_t, 256> freqs{};
        freqs[symbol] = 42ULL;

        const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqs);
        EXPECT_TRUE(!tree.empty());
        EXPECT_TRUE(tree.root() != nullptr);
        EXPECT_TRUE(tree.root()->isLeaf());
        EXPECT_EQ(tree.root()->byte, symbol);
        EXPECT_EQ(tree.root()->frequency, std::size_t{42});
        EXPECT_EQ(tree.nodeCount(), std::size_t{1});
        EXPECT_EQ(tree.leafCount(), std::size_t{1});
        EXPECT_EQ(tree.height(), std::size_t{0});
        EXPECT_EQ(tree.totalFrequency(), std::uint64_t{42});

        const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(tree.root());
        EXPECT_EQ(table.size(), std::size_t{1});
        EXPECT_EQ(table.getCode(symbol), std::string("0"));

        const huffman::TreeVisualizationData vis = tree.getVisualizationData();
        EXPECT_TRUE(vis.rootId.has_value());
        EXPECT_EQ(vis.rootId.value(), std::size_t{0});
        EXPECT_EQ(vis.nodes.size(), std::size_t{1});
        EXPECT_TRUE(vis.edges.empty());
        EXPECT_EQ(vis.nodes[0].byte, symbol);
        EXPECT_TRUE(vis.nodes[0].isLeaf);
        EXPECT_EQ(vis.nodes[0].code, std::string("0"));
    }
    return true;
}

bool testClassicHuffmanOptimalPathLength() {
    // Classic CLRS example: a:45, b:13, c:12, d:16, e:9, f:5 -> optimal cost = 224 bits.
    std::array<std::uint64_t, 256> freqs{};
    freqs['a'] = 45;
    freqs['b'] = 13;
    freqs['c'] = 12;
    freqs['d'] = 16;
    freqs['e'] = 9;
    freqs['f'] = 5;

    const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqs);
    EXPECT_TRUE(!tree.empty());
    EXPECT_EQ(tree.leafCount(), std::size_t{6});
    EXPECT_EQ(tree.nodeCount(), std::size_t{11});
    EXPECT_EQ(tree.totalFrequency(), std::uint64_t{100});
    EXPECT_EQ(tree.root()->frequency, std::size_t{100});

    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(tree.root());
    EXPECT_EQ(table.size(), std::size_t{6});
    EXPECT_TRUE(verifyPrefixFree(table));

    std::uint64_t totalBits = 0;
    for (std::uint8_t ch : {'a', 'b', 'c', 'd', 'e', 'f'}) {
        totalBits += freqs[ch] * table.getCode(ch).size();
    }
    EXPECT_EQ(totalBits, std::uint64_t{224});
    EXPECT_EQ(table.getCode('a').size(), std::size_t{1});
    return true;
}

bool testDeterministicTieBreaking() {
    std::array<std::uint64_t, 256> freqs{};
    freqs['D'] = 10;
    freqs['A'] = 10;
    freqs['C'] = 10;
    freqs['B'] = 10;

    const huffman::HuffmanTree tree1 = huffman::HuffmanTree::build(freqs);
    const huffman::HuffmanTree tree2 = huffman::HuffmanTree::build(freqs);

    EXPECT_EQ(tree1.toVisualizationJson(), tree2.toVisualizationJson());
    EXPECT_EQ(tree1.height(), std::size_t{2});

    const huffman::CodeTable table1 = huffman::HuffmanCodeGenerator::generate(tree1.root());
    const huffman::CodeTable table2 = huffman::HuffmanCodeGenerator::generate(tree2.root());
    for (std::uint8_t ch : {'A', 'B', 'C', 'D'}) {
        EXPECT_EQ(table1.getCode(ch), table2.getCode(ch));
        EXPECT_EQ(table1.getCode(ch).size(), std::size_t{2});
    }
    EXPECT_TRUE(verifyPrefixFree(table1));
    return true;
}

bool testAll256ByteValuesUniformAndSkewed() {
    // 1. Uniform frequencies across all 256 bytes -> balanced depth 8 tree.
    {
        std::array<std::uint64_t, 256> uniform{};
        uniform.fill(5ULL);
        const huffman::HuffmanTree tree = huffman::HuffmanTree::build(uniform);

        EXPECT_EQ(tree.leafCount(), std::size_t{256});
        EXPECT_EQ(tree.nodeCount(), std::size_t{511});
        EXPECT_EQ(tree.height(), std::size_t{8});
        EXPECT_EQ(tree.totalFrequency(), std::uint64_t{256ULL * 5ULL});

        const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(tree.root());
        EXPECT_EQ(table.size(), std::size_t{256});
        EXPECT_TRUE(verifyPrefixFree(table));
        for (std::size_t i = 0; i < 256; ++i) {
            EXPECT_EQ(table.getCode(static_cast<std::uint8_t>(i)).size(), std::size_t{8});
        }
    }

    // 2. Exponentially growing frequencies across 64 symbols -> maximally skewed depth 63.
    {
        std::array<std::uint64_t, 256> skewed{};
        for (std::size_t i = 0; i < 64; ++i) {
            skewed[i] = (std::uint64_t{1} << i);
        }
        // Note: sum(2^0 .. 2^62) < 2^63, and 2^63 + (2^63 - 1) = 2^64 - 1 (fits in uint64_t).
        // Double-check exact sum: 2^64 - 1 fits in uint64_t without overflow.
        const huffman::HuffmanTree tree = huffman::HuffmanTree::build(skewed);
        EXPECT_EQ(tree.leafCount(), std::size_t{64});
        EXPECT_EQ(tree.nodeCount(), std::size_t{127});
        EXPECT_EQ(tree.height(), std::size_t{63});
        EXPECT_EQ(tree.totalFrequency(), std::numeric_limits<std::uint64_t>::max());

        const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(tree.root());
        EXPECT_EQ(table.size(), std::size_t{64});
        EXPECT_TRUE(verifyPrefixFree(table));
        EXPECT_EQ(table.getCode(63).size(), std::size_t{1});
        EXPECT_EQ(table.getCode(0).size(), std::size_t{63});
    }

    return true;
}

bool testFrequencyOverflowThrows() {
    std::array<std::uint64_t, 256> freqs{};
    freqs[0] = std::numeric_limits<std::uint64_t>::max();
    freqs[1] = 1ULL;

    EXPECT_THROW(huffman::HuffmanTree::build(freqs), std::overflow_error);
    return true;
}

bool testMoveSemanticsPreserveOwnership() {
    std::array<std::uint64_t, 256> freqs{};
    freqs['X'] = 3;
    freqs['Y'] = 7;
    freqs['Z'] = 11;

    huffman::HuffmanTree first = huffman::HuffmanTree::build(freqs);
    const huffman::HuffmanNode* originalRoot = first.root();
    const std::string expectedJson = first.toVisualizationJson();

    huffman::HuffmanTree moved(std::move(first));
    EXPECT_TRUE(first.empty());
    EXPECT_TRUE(first.root() == nullptr);
    EXPECT_EQ(first.nodeCount(), std::size_t{0});
    EXPECT_EQ(moved.root(), originalRoot);
    EXPECT_EQ(moved.nodeCount(), std::size_t{5});
    EXPECT_EQ(moved.toVisualizationJson(), expectedJson);

    huffman::HuffmanTree assigned;
    assigned = std::move(moved);
    EXPECT_TRUE(moved.empty());
    EXPECT_TRUE(moved.root() == nullptr);
    EXPECT_EQ(assigned.root(), originalRoot);
    EXPECT_EQ(assigned.toVisualizationJson(), expectedJson);
    return true;
}

bool testTraversalsAndReactVisualizationData() {
    std::array<std::uint64_t, 256> freqs{};
    freqs['"'] = 4;    // Quote character to verify JSON string escaping
    freqs['\\'] = 3;   // Backslash character to verify JSON string escaping
    freqs['\n'] = 2;   // Control character to verify hex/control formatting
    freqs[0x00] = 1;   // Null byte

    const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqs);
    const huffman::TreeVisualizationData vis = tree.getVisualizationData();
    const huffman::CodeTable codeTable = huffman::HuffmanCodeGenerator::generate(tree.root());

    EXPECT_TRUE(vis.rootId.has_value());
    EXPECT_EQ(vis.rootId.value(), std::size_t{0});
    EXPECT_EQ(vis.totalNodes, std::size_t{7});
    EXPECT_EQ(vis.leafCount, std::size_t{4});
    EXPECT_EQ(vis.nodes.size(), std::size_t{7});
    EXPECT_EQ(vis.edges.size(), std::size_t{6});

    // Root should have no parent and total frequency 10.
    EXPECT_TRUE(!vis.nodes[0].parentId.has_value());
    EXPECT_EQ(vis.nodes[0].frequency, std::uint64_t{10});
    EXPECT_TRUE(!vis.nodes[0].isLeaf);
    EXPECT_EQ(vis.nodes[0].edgeLabel, std::string(""));
    EXPECT_EQ(vis.nodes[0].code, std::string(""));

    // Every leaf visualization node's code must match HuffmanCodeGenerator's CodeTable.
    std::size_t seenLeaves = 0;
    for (const auto& node : vis.nodes) {
        if (node.isLeaf) {
            ++seenLeaves;
            EXPECT_TRUE(!node.leftId.has_value());
            EXPECT_TRUE(!node.rightId.has_value());
            EXPECT_EQ(node.code, codeTable.getCode(node.byte));
        } else {
            EXPECT_TRUE(node.leftId.has_value());
            EXPECT_TRUE(node.rightId.has_value());
        }
    }
    EXPECT_EQ(seenLeaves, std::size_t{4});

    // Edge parent/child relationships must be consistent.
    for (const auto& edge : vis.edges) {
        const auto& parent = vis.nodes[edge.fromId];
        const auto& child = vis.nodes[edge.toId];
        EXPECT_TRUE(child.parentId.has_value());
        EXPECT_EQ(child.parentId.value(), parent.id);
        EXPECT_EQ(child.depth, parent.depth + 1U);
        EXPECT_EQ(child.edgeLabel, std::string(1, edge.bit));
        if (edge.bit == '0') {
            EXPECT_EQ(parent.leftId.value(), child.id);
        } else {
            EXPECT_EQ(parent.rightId.value(), child.id);
        }
    }

    // Pre-order, in-order, and level-order must all contain the same 7 unique node IDs.
    const auto pre = tree.preOrderTraversal();
    const auto in = tree.inOrderTraversal();
    const auto level = tree.levelOrderTraversal();
    EXPECT_EQ(pre.size(), std::size_t{7});
    EXPECT_EQ(in.size(), std::size_t{7});
    EXPECT_EQ(level.size(), std::size_t{7});
    EXPECT_EQ(pre[0].id, std::size_t{0});
    EXPECT_EQ(level[0].id, std::size_t{0});

    std::set<std::size_t> preIds;
    std::set<std::size_t> inIds;
    for (std::size_t i = 0; i < 7; ++i) {
        preIds.insert(pre[i].id);
        inIds.insert(in[i].id);
        EXPECT_EQ(level[i].id, i);
    }
    EXPECT_EQ(preIds.size(), std::size_t{7});
    EXPECT_EQ(inIds.size(), std::size_t{7});

    // JSON output should contain escaped special characters and expected top-level keys.
    const std::string json = tree.toVisualizationJson();
    EXPECT_TRUE(json.find("\"rootId\":0") != std::string::npos);
    EXPECT_TRUE(json.find("\"totalNodes\":7") != std::string::npos);
    EXPECT_TRUE(json.find("\"nodes\":[") != std::string::npos);
    EXPECT_TRUE(json.find("\"edges\":[") != std::string::npos);
    EXPECT_TRUE(json.find("\"label\":\"\\\"\"") != std::string::npos);
    EXPECT_TRUE(json.find("\"label\":\"\\\\\"") != std::string::npos);
    EXPECT_TRUE(json.find("\"label\":\"0x0A\"") != std::string::npos);
    EXPECT_TRUE(json.find("\"label\":\"0x00\"") != std::string::npos);
    return true;
}

bool testEndToEndIntegrationWithCodeGenAndBitIO() {
    std::vector<std::uint8_t> payload;
    for (int repeat = 0; repeat < 4; ++repeat) {
        for (int b = 0; b < 256; ++b) {
            if (b % 3 == 0 || b < 32 || b > 240) {
                payload.push_back(static_cast<std::uint8_t>(b));
            }
        }
    }
    payload.push_back(0x00);
    payload.push_back(0x00);
    payload.push_back(0xFF);

    std::array<std::uint64_t, 256> freqs{};
    for (std::uint8_t b : payload) {
        ++freqs[b];
    }

    const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqs);
    const huffman::CodeTable table = huffman::HuffmanCodeGenerator::generate(tree.root());

    std::ostringstream compressed(std::ios::binary);
    huffman::BitWriter writer(compressed);
    for (std::uint8_t b : payload) {
        writer.writeCode(table.getCode(b));
    }
    const std::uint8_t padding = writer.flush();

    std::istringstream in(compressed.str(), std::ios::binary);
    huffman::BitReader reader(in, padding);

    std::vector<std::uint8_t> decoded;
    decoded.reserve(payload.size());
    const huffman::HuffmanNode* cursor = tree.root();
    while (reader.hasMoreBits()) {
        const auto bit = reader.readBit();
        EXPECT_TRUE(bit.has_value());
        cursor = bit.value() ? cursor->right : cursor->left;
        EXPECT_TRUE(cursor != nullptr);
        if (cursor->isLeaf()) {
            decoded.push_back(cursor->byte);
            cursor = tree.root();
        }
    }

    EXPECT_EQ(cursor, tree.root());
    EXPECT_EQ(decoded, payload);
    return true;
}

}  // namespace

int main() {
    runTest("EmptyFrequenciesBuildsEmptyTree", testEmptyFrequenciesBuildsEmptyTree);
    runTest("SingleUniqueByteTree", testSingleUniqueByteTree);
    runTest("ClassicHuffmanOptimalPathLength", testClassicHuffmanOptimalPathLength);
    runTest("DeterministicTieBreaking", testDeterministicTieBreaking);
    runTest("All256ByteValuesUniformAndSkewed", testAll256ByteValuesUniformAndSkewed);
    runTest("FrequencyOverflowThrows", testFrequencyOverflowThrows);
    runTest("MoveSemanticsPreserveOwnership", testMoveSemanticsPreserveOwnership);
    runTest("TraversalsAndReactVisualizationData", testTraversalsAndReactVisualizationData);
    runTest("EndToEndIntegrationWithCodeGenAndBitIO", testEndToEndIntegrationWithCodeGenAndBitIO);

    std::cout << "\nSummary: " << (gTestsRun - gTestsFailed) << "/" << gTestsRun
              << " tests passed.\n";
    return gTestsFailed == 0 ? 0 : 1;
}
