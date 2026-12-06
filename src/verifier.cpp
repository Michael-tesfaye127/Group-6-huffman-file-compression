// verifier.cpp
// Member 6 (Tsion Birhanu): byte-by-byte verification of restored files.

#include <fstream>

#include "huffman/decompressor.hpp"

namespace huffman {

VerificationResult verifyBuffers(const std::vector<std::uint8_t>& a,
                                 const std::vector<std::uint8_t>& b) {
    VerificationResult r;
    r.size_a = a.size();
    r.size_b = b.size();
    const std::size_t common = a.size() < b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < common; ++i) {
        if (a[i] != b[i]) {
            r.first_difference = i;
            r.message = "Files differ at byte " + std::to_string(i) + ".";
            return r;
        }
    }
    if (a.size() != b.size()) {
        r.first_difference = common;
        r.message = "Files differ in size (" + std::to_string(a.size()) +
                    " vs " + std::to_string(b.size()) + " bytes).";
        return r;
    }
    r.identical = true;
    r.message = "Files are identical (" + std::to_string(a.size()) + " bytes).";
    return r;
}

VerificationResult verifyFiles(const std::string& path_a,
                               const std::string& path_b) {
    std::ifstream fa(path_a, std::ios::binary);
    if (!fa) {
        throw DecompressionException(DecompressError::FileNotFound,
                                     "Cannot open file: " + path_a);
    }
    std::ifstream fb(path_b, std::ios::binary);
    if (!fb) {
        throw DecompressionException(DecompressError::FileNotFound,
                                     "Cannot open file: " + path_b);
    }

    VerificationResult r;
    constexpr std::size_t kChunk = 1 << 16;
    std::vector<char> ba(kChunk), bb(kChunk);
    std::uint64_t offset = 0;
    bool found_difference = false;

    while (true) {
        fa.read(ba.data(), kChunk);
        fb.read(bb.data(), kChunk);
        const std::size_t na = static_cast<std::size_t>(fa.gcount());
        const std::size_t nb = static_cast<std::size_t>(fb.gcount());
        r.size_a += na;
        r.size_b += nb;
        if (!found_difference) {
            const std::size_t common = na < nb ? na : nb;
            for (std::size_t i = 0; i < common; ++i) {
                if (ba[i] != bb[i]) {
                    r.first_difference = offset + i;
                    found_difference = true;
                    break;
                }
            }
            if (!found_difference && na != nb) {
                r.first_difference = offset + common;
                found_difference = true;
            }
        }
        offset += na < nb ? na : nb;
        if (na == 0 && nb == 0) break;
    }

    if (r.size_a != r.size_b) {
        r.message = "Files differ in size (" + std::to_string(r.size_a) +
                    " vs " + std::to_string(r.size_b) + " bytes).";
    } else if (found_difference) {
        r.message = "Files differ at byte " +
                    std::to_string(r.first_difference) + ".";
    } else {
        r.identical = true;
        r.message =
            "Files are identical (" + std::to_string(r.size_a) + " bytes).";
    }
    return r;
}

}  // namespace huffman
