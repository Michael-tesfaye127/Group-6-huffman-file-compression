#pragma once

#include "huffman/huffman_node.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace huffman {

/**
 * @brief Node metadata produced by HuffmanTree traversals for frontend visualization.
 */
struct VisualizationNode {
    std::size_t id{0};
    std::optional<std::size_t> parentId{std::nullopt};
    std::optional<std::size_t> leftId{std::nullopt};
    std::optional<std::size_t> rightId{std::nullopt};
    std::uint8_t byte{0};
    std::uint64_t frequency{0};
    bool isLeaf{false};
    std::size_t depth{0};
    std::string edgeLabel{};
    std::string code{};
};

/**
 * @brief Directed edge metadata connecting a parent node to a child node.
 */
struct VisualizationEdge {
    std::size_t fromId{0};
    std::size_t toId{0};
    char bit{'0'};
};

/**
 * @brief Complete tree snapshot suitable for React frontend visualization.
 */
struct TreeVisualizationData {
    std::optional<std::size_t> rootId{std::nullopt};
    std::size_t totalNodes{0};
    std::size_t leafCount{0};
    std::size_t height{0};
    std::vector<VisualizationNode> nodes{};
    std::vector<VisualizationEdge> edges{};
};

/**
 * @brief Constructs and owns a Huffman coding tree built from byte frequencies.
 *
 * Uses a min-priority queue (`std::priority_queue` with a custom deterministic
 * comparator) over all non-zero frequencies in a 256-byte alphabet.
 * All `HuffmanNode` instances are owned via `std::unique_ptr`, while exposing a
 * non-owning `const HuffmanNode* root()` pointer compatible with
 * `HuffmanCodeGenerator::generate()`.
 */
class HuffmanTree {
public:
    static constexpr std::size_t kAlphabetSize = 256;

    HuffmanTree() noexcept = default;
    ~HuffmanTree() = default;

    HuffmanTree(const HuffmanTree&) = delete;
    HuffmanTree& operator=(const HuffmanTree&) = delete;

    HuffmanTree(HuffmanTree&& other) noexcept;
    HuffmanTree& operator=(HuffmanTree&& other) noexcept;

    /**
     * @brief Builds a Huffman tree from a 256-entry byte frequency table.
     *
     * Edge cases:
     * - If all frequencies are 0 (empty input), returns an empty tree (`root() == nullptr`).
     * - If exactly one byte has a non-zero frequency, returns a single-leaf tree.
     * - Ties between equal frequencies are broken deterministically by node creation
     *   order (ascending byte order for leaves, then merge order for internal nodes).
     *
     * @param frequencies Array indexed by byte value (0-255) holding symbol counts.
     * @return Constructed HuffmanTree owning all allocated nodes.
     * @throws std::overflow_error if cumulative frequencies exceed integer limits.
     */
    static HuffmanTree build(const std::array<std::uint64_t, kAlphabetSize>& frequencies);

    /**
     * @brief Returns a non-owning pointer to the root node, or nullptr if empty.
     */
    const HuffmanNode* root() const noexcept;

    /**
     * @brief Returns true if the tree has no nodes (built from all-zero frequencies).
     */
    bool empty() const noexcept;

    /**
     * @brief Returns the total number of nodes (leaves + internal nodes) in the tree.
     */
    std::size_t nodeCount() const noexcept;

    /**
     * @brief Returns the number of leaf nodes (unique non-zero symbols) in the tree.
     */
    std::size_t leafCount() const noexcept;

    /**
     * @brief Returns the height of the tree in edges (0 for empty or single-leaf trees).
     */
    std::size_t height() const noexcept;

    /**
     * @brief Returns the total frequency stored at the root (0 if empty).
     */
    std::uint64_t totalFrequency() const noexcept;

    /**
     * @brief Returns structured level-order nodes, edges, and summary metrics
     *        for React frontend tree visualization.
     */
    TreeVisualizationData getVisualizationData() const;

    /**
     * @brief Returns all nodes in pre-order (root, left, right) with IDs matching
     *        `getVisualizationData()`.
     */
    std::vector<VisualizationNode> preOrderTraversal() const;

    /**
     * @brief Returns all nodes in in-order (left, root, right) with IDs matching
     *        `getVisualizationData()`.
     */
    std::vector<VisualizationNode> inOrderTraversal() const;

    /**
     * @brief Returns all nodes in level-order (BFS) with IDs matching
     *        `getVisualizationData()`.
     */
    std::vector<VisualizationNode> levelOrderTraversal() const;

    /**
     * @brief Serializes `getVisualizationData()` to a valid RFC 8259 JSON string
     *        for direct consumption by a React frontend.
     */
    std::string toVisualizationJson() const;

private:
    std::vector<std::unique_ptr<HuffmanNode>> ownedNodes_{};
    HuffmanNode* root_{nullptr};
    std::size_t leafCount_{0};
    std::size_t height_{0};
    std::uint64_t totalFrequency_{0};
};

}  // namespace huffman
