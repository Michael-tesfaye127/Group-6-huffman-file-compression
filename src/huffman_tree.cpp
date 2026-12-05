#include "huffman/huffman_tree.hpp"

#include <iomanip>
#include <limits>
#include <queue>
#include <sstream>
#include <stack>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace huffman {
namespace {

struct HeapItem {
    HuffmanNode* node{nullptr};
    std::uint64_t frequency{0};
    std::size_t order{0};
};

struct MinHeapCompare {
    bool operator()(const HeapItem& lhs, const HeapItem& rhs) const noexcept {
        if (lhs.frequency != rhs.frequency) {
            return lhs.frequency > rhs.frequency;
        }
        return lhs.order > rhs.order;
    }
};

std::string formatLeafLabel(std::uint8_t byte) {
    if (byte >= 0x20U && byte <= 0x7EU) {
        return std::string(1, static_cast<char>(byte));
    }
    std::ostringstream oss;
    oss << "0x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
        << static_cast<unsigned int>(byte);
    return oss.str();
}

void appendJsonEscapedString(std::string& out, std::string_view text) {
    out.push_back('"');
    for (unsigned char ch : text) {
        switch (ch) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (ch < 0x20U) {
                    std::ostringstream oss;
                    oss << "\\u00" << std::uppercase << std::hex << std::setw(2)
                        << std::setfill('0') << static_cast<unsigned int>(ch);
                    out += oss.str();
                } else {
                    out.push_back(static_cast<char>(ch));
                }
                break;
        }
    }
    out.push_back('"');
}

void appendOptionalId(std::string& out, const std::optional<std::size_t>& id) {
    if (id.has_value()) {
        out += std::to_string(id.value());
    } else {
        out += "null";
    }
}

struct BuildContext {
    TreeVisualizationData data;
    std::unordered_map<const HuffmanNode*, std::size_t> idByPtr;
};

BuildContext buildVisualizationContext(const HuffmanNode* root,
                                         std::size_t nodeCount,
                                         std::size_t leafCount,
                                         std::size_t height) {
    BuildContext ctx;
    ctx.data.totalNodes = nodeCount;
    ctx.data.leafCount = leafCount;
    ctx.data.height = height;

    if (root == nullptr) {
        return ctx;
    }

    struct BfsQueueItem {
        const HuffmanNode* node;
        std::optional<std::size_t> parentId;
        std::size_t depth;
        std::string edgeLabel;
        std::string code;
    };

    ctx.data.nodes.reserve(nodeCount);
    ctx.data.edges.reserve(nodeCount > 0 ? nodeCount - 1 : 0);
    ctx.idByPtr.reserve(nodeCount);

    std::queue<BfsQueueItem> q;
    const std::string rootCode = root->isLeaf() ? "0" : "";
    q.push(BfsQueueItem{root, std::nullopt, 0U, "", rootCode});

    while (!q.empty()) {
        BfsQueueItem current = std::move(q.front());
        q.pop();

        const std::size_t currentId = ctx.data.nodes.size();
        ctx.idByPtr.emplace(current.node, currentId);

        if (current.parentId.has_value()) {
            const std::size_t parentIdx = current.parentId.value();
            const char bit = current.edgeLabel.empty() ? '0' : current.edgeLabel[0];
            if (bit == '0') {
                ctx.data.nodes[parentIdx].leftId = currentId;
            } else {
                ctx.data.nodes[parentIdx].rightId = currentId;
            }
            ctx.data.edges.push_back(VisualizationEdge{parentIdx, currentId, bit});
        }

        VisualizationNode visNode;
        visNode.id = currentId;
        visNode.parentId = current.parentId;
        visNode.byte = current.node->isLeaf() ? current.node->byte : 0U;
        visNode.frequency = static_cast<std::uint64_t>(current.node->frequency);
        visNode.isLeaf = current.node->isLeaf();
        visNode.depth = current.depth;
        visNode.edgeLabel = std::move(current.edgeLabel);
        visNode.code = current.code;

        ctx.data.nodes.push_back(std::move(visNode));

        if (current.node->left != nullptr) {
            q.push(BfsQueueItem{
                current.node->left,
                currentId,
                current.depth + 1U,
                "0",
                current.code + "0",
            });
        }
        if (current.node->right != nullptr) {
            q.push(BfsQueueItem{
                current.node->right,
                currentId,
                current.depth + 1U,
                "1",
                current.code + "1",
            });
        }
    }

    ctx.data.rootId = 0U;
    return ctx;
}

}  // namespace

HuffmanTree::HuffmanTree(HuffmanTree&& other) noexcept
    : ownedNodes_(std::move(other.ownedNodes_)),
      root_(other.root_),
      leafCount_(other.leafCount_),
      height_(other.height_),
      totalFrequency_(other.totalFrequency_) {
    other.root_ = nullptr;
    other.leafCount_ = 0;
    other.height_ = 0;
    other.totalFrequency_ = 0;
}

HuffmanTree& HuffmanTree::operator=(HuffmanTree&& other) noexcept {
    if (this != &other) {
        ownedNodes_ = std::move(other.ownedNodes_);
        root_ = other.root_;
        leafCount_ = other.leafCount_;
        height_ = other.height_;
        totalFrequency_ = other.totalFrequency_;

        other.root_ = nullptr;
        other.leafCount_ = 0;
        other.height_ = 0;
        other.totalFrequency_ = 0;
    }
    return *this;
}

HuffmanTree HuffmanTree::build(const std::array<std::uint64_t, kAlphabetSize>& frequencies) {
    HuffmanTree tree;

    std::size_t nonZeroCount = 0;
    for (std::uint64_t freq : frequencies) {
        if (freq > 0U) {
            ++nonZeroCount;
        }
    }

    if (nonZeroCount == 0U) {
        return tree;
    }

    tree.ownedNodes_.reserve(2U * nonZeroCount - 1U);
    tree.leafCount_ = nonZeroCount;

    std::priority_queue<HeapItem, std::vector<HeapItem>, MinHeapCompare> minHeap;
    std::size_t nextOrder = 0U;

    for (std::size_t i = 0; i < kAlphabetSize; ++i) {
        const std::uint64_t freq = frequencies[i];
        if (freq == 0U) {
            continue;
        }
        if (freq > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
            throw std::overflow_error("HuffmanTree::build: symbol frequency exceeds std::size_t limit.");
        }

        auto leaf = std::make_unique<HuffmanNode>(HuffmanNode{
            static_cast<std::uint8_t>(i),
            static_cast<std::size_t>(freq),
            nullptr,
            nullptr,
        });
        HuffmanNode* leafPtr = leaf.get();
        tree.ownedNodes_.push_back(std::move(leaf));
        minHeap.push(HeapItem{leafPtr, freq, nextOrder++});
    }

    while (minHeap.size() > 1U) {
        const HeapItem leftItem = minHeap.top();
        minHeap.pop();
        const HeapItem rightItem = minHeap.top();
        minHeap.pop();

        if (leftItem.frequency > std::numeric_limits<std::uint64_t>::max() - rightItem.frequency) {
            throw std::overflow_error("HuffmanTree::build: combined frequency exceeds uint64_t limit.");
        }
        const std::uint64_t combinedFreq = leftItem.frequency + rightItem.frequency;
        if (combinedFreq > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
            throw std::overflow_error("HuffmanTree::build: combined frequency exceeds std::size_t limit.");
        }

        auto internal = std::make_unique<HuffmanNode>(HuffmanNode{
            0U,
            static_cast<std::size_t>(combinedFreq),
            leftItem.node,
            rightItem.node,
        });
        HuffmanNode* internalPtr = internal.get();
        tree.ownedNodes_.push_back(std::move(internal));
        minHeap.push(HeapItem{internalPtr, combinedFreq, nextOrder++});
    }

    const HeapItem rootItem = minHeap.top();
    tree.root_ = rootItem.node;
    tree.totalFrequency_ = rootItem.frequency;

    // Compute tree height iteratively to avoid deep recursion on skewed 256-symbol trees.
    std::size_t maxDepth = 0U;
    std::stack<std::pair<const HuffmanNode*, std::size_t>> depthStack;
    depthStack.emplace(tree.root_, 0U);
    while (!depthStack.empty()) {
        const auto [node, depth] = depthStack.top();
        depthStack.pop();
        if (depth > maxDepth) {
            maxDepth = depth;
        }
        if (node->right != nullptr) {
            depthStack.emplace(node->right, depth + 1U);
        }
        if (node->left != nullptr) {
            depthStack.emplace(node->left, depth + 1U);
        }
    }
    tree.height_ = maxDepth;

    return tree;
}

const HuffmanNode* HuffmanTree::root() const noexcept {
    return root_;
}

bool HuffmanTree::empty() const noexcept {
    return root_ == nullptr;
}

std::size_t HuffmanTree::nodeCount() const noexcept {
    return ownedNodes_.size();
}

std::size_t HuffmanTree::leafCount() const noexcept {
    return leafCount_;
}

std::size_t HuffmanTree::height() const noexcept {
    return height_;
}

std::uint64_t HuffmanTree::totalFrequency() const noexcept {
    return totalFrequency_;
}

TreeVisualizationData HuffmanTree::getVisualizationData() const {
    return buildVisualizationContext(root_, ownedNodes_.size(), leafCount_, height_).data;
}

std::vector<VisualizationNode> HuffmanTree::preOrderTraversal() const {
    if (root_ == nullptr) {
        return {};
    }

    const BuildContext ctx =
        buildVisualizationContext(root_, ownedNodes_.size(), leafCount_, height_);
    std::vector<VisualizationNode> result;
    result.reserve(ctx.data.nodes.size());

    std::stack<const HuffmanNode*> stack;
    stack.push(root_);
    while (!stack.empty()) {
        const HuffmanNode* current = stack.top();
        stack.pop();

        const std::size_t id = ctx.idByPtr.at(current);
        result.push_back(ctx.data.nodes[id]);

        if (current->right != nullptr) {
            stack.push(current->right);
        }
        if (current->left != nullptr) {
            stack.push(current->left);
        }
    }
    return result;
}

std::vector<VisualizationNode> HuffmanTree::inOrderTraversal() const {
    if (root_ == nullptr) {
        return {};
    }

    const BuildContext ctx =
        buildVisualizationContext(root_, ownedNodes_.size(), leafCount_, height_);
    std::vector<VisualizationNode> result;
    result.reserve(ctx.data.nodes.size());

    std::stack<const HuffmanNode*> stack;
    const HuffmanNode* current = root_;
    while (current != nullptr || !stack.empty()) {
        while (current != nullptr) {
            stack.push(current);
            current = current->left;
        }
        current = stack.top();
        stack.pop();

        const std::size_t id = ctx.idByPtr.at(current);
        result.push_back(ctx.data.nodes[id]);

        current = current->right;
    }
    return result;
}

std::vector<VisualizationNode> HuffmanTree::levelOrderTraversal() const {
    return getVisualizationData().nodes;
}

std::string HuffmanTree::toVisualizationJson() const {
    const TreeVisualizationData data = getVisualizationData();

    std::string json;
    json.reserve(256U + data.nodes.size() * 160U + data.edges.size() * 48U);

    json += "{\"rootId\":";
    appendOptionalId(json, data.rootId);
    json += ",\"totalNodes\":" + std::to_string(data.totalNodes);
    json += ",\"leafCount\":" + std::to_string(data.leafCount);
    json += ",\"height\":" + std::to_string(data.height);

    json += ",\"nodes\":[";
    for (std::size_t i = 0; i < data.nodes.size(); ++i) {
        if (i > 0U) {
            json.push_back(',');
        }
        const VisualizationNode& node = data.nodes[i];
        json += "{\"id\":" + std::to_string(node.id);
        json += ",\"parentId\":";
        appendOptionalId(json, node.parentId);
        json += ",\"leftId\":";
        appendOptionalId(json, node.leftId);
        json += ",\"rightId\":";
        appendOptionalId(json, node.rightId);

        json += ",\"byte\":";
        if (node.isLeaf) {
            json += std::to_string(static_cast<unsigned int>(node.byte));
        } else {
            json += "null";
        }

        const std::string label = node.isLeaf
                                      ? formatLeafLabel(node.byte)
                                      : ("Internal (" + std::to_string(node.frequency) + ")");
        json += ",\"label\":";
        appendJsonEscapedString(json, label);

        json += ",\"frequency\":" + std::to_string(node.frequency);
        json += ",\"isLeaf\":";
        json += (node.isLeaf ? "true" : "false");
        json += ",\"depth\":" + std::to_string(node.depth);
        json += ",\"edgeLabel\":";
        appendJsonEscapedString(json, node.edgeLabel);
        json += ",\"code\":";
        appendJsonEscapedString(json, node.code);
        json.push_back('}');
    }
    json += "]";

    json += ",\"edges\":[";
    for (std::size_t i = 0; i < data.edges.size(); ++i) {
        if (i > 0U) {
            json.push_back(',');
        }
        const VisualizationEdge& edge = data.edges[i];
        json += "{\"fromId\":" + std::to_string(edge.fromId);
        json += ",\"toId\":" + std::to_string(edge.toId);
        json += ",\"bit\":\"";
        json.push_back(edge.bit);
        json += "\"}";
    }
    json += "]}";

    return json;
}

}  // namespace huffman
