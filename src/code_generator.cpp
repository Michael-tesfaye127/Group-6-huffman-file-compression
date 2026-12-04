#include "huffman/code_generator.hpp"

namespace huffman {

CodeTable HuffmanCodeGenerator::generate(const HuffmanNode* root) {
    CodeTable table;
    if (root == nullptr) {
        return table;
    }

    // Single-node tree edge case: assign a 1-bit code ("0") so the symbol
    // has a non-empty binary representation.
    if (root->isLeaf()) {
        table.setCode(root->byte, "0");
        return table;
    }

    std::string currentCode;
    currentCode.reserve(32);
    traverse(root, currentCode, table);
    return table;
}

void HuffmanCodeGenerator::traverse(const HuffmanNode* node,
                                    std::string& currentCode,
                                    CodeTable& table) {
    if (node == nullptr) {
        return;
    }

    if (node->isLeaf()) {
        table.setCode(node->byte, currentCode);
        return;
    }

    if (node->left != nullptr) {
        currentCode.push_back('0');
        traverse(node->left, currentCode, table);
        currentCode.pop_back();
    }

    if (node->right != nullptr) {
        currentCode.push_back('1');
        traverse(node->right, currentCode, table);
        currentCode.pop_back();
    }
}

}  // namespace huffman
