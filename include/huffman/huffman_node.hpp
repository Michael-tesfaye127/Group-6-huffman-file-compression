#pragma once

#include <cstddef>
#include <cstdint>

namespace huffman {

/**
 * @brief Represents a node in a Huffman coding tree.
 *
 * Compatible with external Huffman tree construction modules:
 * leaf nodes have both `left` and `right` set to `nullptr` and store
 * the byte symbol in `byte`.
 */
struct HuffmanNode {
    std::uint8_t byte{0};
    std::size_t frequency{0};
    HuffmanNode* left{nullptr};
    HuffmanNode* right{nullptr};

    /**
     * @brief Checks whether this node is a leaf node.
     * @return true if both children are nullptr, false otherwise.
     */
    bool isLeaf() const noexcept {
        return left == nullptr && right == nullptr;
    }
};

}  // namespace huffman
