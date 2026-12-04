#pragma once

#include "huffman/code_table.hpp"
#include "huffman/huffman_node.hpp"

#include <string>

namespace huffman {

/**
 * @brief Generates binary Huffman codes by traversing a constructed Huffman tree.
 */
class HuffmanCodeGenerator {
public:
    /**
     * @brief Traverses the given Huffman tree and populates a CodeTable.
     *
     * Edge cases:
     * - If `root` is nullptr (empty input), returns an empty CodeTable.
     * - If `root` is a single leaf node (single-byte alphabet), assigns "0"
     *   to `root->byte` so every symbol has a non-empty 1-bit code.
     * - Left edges append '0'; right edges append '1'.
     *
     * @param root Pointer to the root of the Huffman tree (may be nullptr).
     * @return CodeTable mapping each leaf byte (0-255) to its binary code.
     */
    static CodeTable generate(const HuffmanNode* root);

private:
    static void traverse(const HuffmanNode* node, std::string& currentCode, CodeTable& table);
};

}  // namespace huffman
