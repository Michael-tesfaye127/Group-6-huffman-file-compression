// test_encoder.hpp
// TEST-ONLY reference encoder that writes the agreed .huf format.
//
// This is NOT the project's compressor (that is Mubarek's module, Member 5).
// It exists only so the decompressor can be tested on its own before the
// compression branch is merged. It deliberately uses a different (simple
// O(n^2)) tree-building algorithm with the same tie-breaking rule, so the
// tests also check that the rule is applied consistently.
// After integration, the tests should also round-trip through the real
// compressor.

#ifndef TEST_ENCODER_HPP
#define TEST_ENCODER_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "huffman_format.hpp"

namespace testenc {

inline void putU16(std::vector<std::uint8_t>& o, std::uint16_t v) {
    o.push_back(static_cast<std::uint8_t>(v));
    o.push_back(static_cast<std::uint8_t>(v >> 8));
}
inline void putU32(std::vector<std::uint8_t>& o, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) o.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}
inline void putU64(std::vector<std::uint8_t>& o, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) o.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

struct Node {
    std::uint64_t freq;
    std::uint8_t min_symbol;
    int left, right;       // -1 for leaf
    std::uint8_t symbol;
};

inline void assignCodes(const std::vector<Node>& nodes, int index,
                        const std::string& prefix,
                        std::vector<std::string>& codes) {
    const Node& n = nodes[static_cast<std::size_t>(index)];
    if (n.left < 0) {
        codes[n.symbol] = prefix.empty() ? "0" : prefix;
        return;
    }
    assignCodes(nodes, n.left, prefix + "0", codes);
    assignCodes(nodes, n.right, prefix + "1", codes);
}

inline std::vector<std::uint8_t> encode(const std::vector<std::uint8_t>& data) {
    std::uint64_t freq[256] = {};
    for (std::uint8_t b : data) ++freq[b];

    std::vector<Node> nodes;
    std::vector<int> active;
    for (int s = 0; s < 256; ++s) {
        if (freq[s]) {
            nodes.push_back({freq[s], static_cast<std::uint8_t>(s), -1, -1,
                             static_cast<std::uint8_t>(s)});
            active.push_back(static_cast<int>(nodes.size() - 1));
        }
    }
    auto less = [&](int a, int b) {
        const Node& x = nodes[static_cast<std::size_t>(a)];
        const Node& y = nodes[static_cast<std::size_t>(b)];
        return x.freq != y.freq ? x.freq < y.freq : x.min_symbol < y.min_symbol;
    };
    auto popMin = [&]() {
        std::size_t best = 0;
        for (std::size_t i = 1; i < active.size(); ++i)
            if (less(active[i], active[best])) best = i;
        const int v = active[best];
        active.erase(active.begin() + static_cast<std::ptrdiff_t>(best));
        return v;
    };
    while (active.size() > 1) {
        const int a = popMin();
        const int b = popMin();
        const Node na = nodes[static_cast<std::size_t>(a)];
        const Node nb = nodes[static_cast<std::size_t>(b)];
        nodes.push_back({na.freq + nb.freq,
                         na.min_symbol < nb.min_symbol ? na.min_symbol : nb.min_symbol,
                         a, b, 0});
        active.push_back(static_cast<int>(nodes.size() - 1));
    }

    std::vector<std::string> codes(256);
    if (!active.empty()) assignCodes(nodes, active[0], "", codes);

    std::vector<std::uint8_t> payload;
    std::uint64_t bits = 0;
    std::uint8_t cur = 0;
    for (std::uint8_t b : data) {
        for (char c : codes[b]) {
            cur = static_cast<std::uint8_t>((cur << 1) | (c == '1'));
            if (++bits % 8 == 0) { payload.push_back(cur); cur = 0; }
        }
    }
    if (bits % 8) payload.push_back(static_cast<std::uint8_t>(cur << (8 - bits % 8)));

    std::vector<std::uint8_t> out(huffman::kMagic.begin(), huffman::kMagic.end());
    out.push_back(huffman::kFormatVersion);
    out.push_back(0);
    std::uint16_t count = 0;
    for (int s = 0; s < 256; ++s) if (freq[s]) ++count;
    putU16(out, count);
    putU64(out, data.size());
    putU64(out, bits);
    putU32(out, huffman::crc32(data));
    for (int s = 0; s < 256; ++s) {
        if (freq[s]) {
            out.push_back(static_cast<std::uint8_t>(s));
            putU64(out, freq[s]);
        }
    }
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

}  // namespace testenc

#endif  // TEST_ENCODER_HPP
