// test_decompression.cpp
// Member 6 (Tsion Birhanu): tests for decompression and verification.
// Build & run:  make test     (or: cmake --build build && ctest)

#include <cstdio>
#include <functional>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "huffman/decompressor.hpp"
#include "huffman/code_generator.hpp"
#include "huffman/crc32.hpp"
#include "huffman/file_format.hpp"
#include "huffman/huffman_tree.hpp"
#include "test_encoder.hpp"

using namespace huffman;
using Bytes = std::vector<std::uint8_t>;

namespace {

int g_passed = 0;
int g_failed = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (!(cond)) {                                                      \
            throw std::runtime_error(std::string("CHECK failed: ") + #cond + \
                                     " (line " + std::to_string(__LINE__) + ")"); \
        }                                                                   \
    } while (0)

void run(const std::string& name, const std::function<void()>& fn) {
    try {
        fn();
        ++g_passed;
        std::cout << "[PASS] " << name << "\n";
    } catch (const std::exception& e) {
        ++g_failed;
        std::cout << "[FAIL] " << name << " -> " << e.what() << "\n";
    }
}

Bytes fromString(const std::string& s) { return Bytes(s.begin(), s.end()); }

Bytes randomBytes(std::size_t n, unsigned seed, int alphabet = 256) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> dist(0, alphabet - 1);
    Bytes b(n);
    for (auto& x : b) x = static_cast<std::uint8_t>(dist(rng));
    return b;
}

void roundTrip(const Bytes& original) {
    const Bytes compressed = testenc::encode(original);
    const DecompressionResult r = decompressBuffer(compressed);
    CHECK(r.checksum_ok);
    CHECK(verifyBuffers(original, r.data).identical);
}

// Expects decompressBuffer to throw with the given error code.
void expectError(const Bytes& file, DecompressError expected) {
    try {
        decompressBuffer(file);
    } catch (const DecompressionException& e) {
        if (e.code() != expected) {
            throw std::runtime_error(std::string("wrong error: got ") +
                                     errorCodeName(e.code()) + ", expected " +
                                     errorCodeName(expected) + " (" + e.what() + ")");
        }
        return;
    }
    throw std::runtime_error(std::string("no error thrown, expected ") +
                             errorCodeName(expected));
}

void setU64(Bytes& b, std::size_t off, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) b[off + i] = static_cast<std::uint8_t>(v >> (8 * i));
}

std::string tempPath(const std::string& name) {
    return std::string("test_tmp_") + name;
}

}  // namespace

int main() {
    // ------------------------------------------------------------ basics
    run("crc32 known value (\"123456789\" = cbf43926)", [] {
        CHECK(crc32(fromString("123456789")) == 0xCBF43926U);
        CHECK(crc32(Bytes{}) == 0U);
    });

    run("hand-built file \"aab\" decodes correctly", [] {
        // freq a=2, b=1 -> tree: left=b(1), right=a(2) -> b=0, a=1
        // "aab" -> bits 1 1 0 -> 0xC0, encoded_bits = 3
        Bytes f = {'H', 'U', 'F', '6', 1, 5, 2, 0};
        for (std::uint64_t v : {3ULL, 3ULL}) {
            for (int i = 0; i < 8; ++i) f.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
        }
        for (std::uint32_t v = 0x690E2297U, i = 0; i < 4; ++i) f.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
        f.push_back('a'); for (int i = 0; i < 8; ++i) f.push_back(i == 0 ? 2 : 0);
        f.push_back('b'); for (int i = 0; i < 8; ++i) f.push_back(i == 0 ? 1 : 0);
        f.push_back(0xC0);
        const DecompressionResult r = decompressBuffer(f);
        CHECK(r.data == fromString("aab"));
        CHECK(f == testenc::encode(fromString("aab")));  // encoder agrees
    });

    // ------------------------------------------------------- edge cases
    run("empty file", [] {
        const Bytes c = testenc::encode({});
        CHECK(c.size() == CompressedFileHeader::kFixedHeaderSize);
        const DecompressionResult r = decompressBuffer(c);
        CHECK(r.data.empty());
    });
    run("single byte file", [] { roundTrip({0x41}); });
    run("one unique byte repeated (10000 x 'z')", [] {
        const Bytes data(10000, 'z');
        const Bytes c = testenc::encode(data);
        CHECK(c.size() == CompressedFileHeader::kFixedHeaderSize + 9 + 1250);  // 1 bit per byte
        roundTrip(data);
    });
    run("two unique bytes", [] { roundTrip(fromString("abababbbbbaaaab")); });
    run("byte value 0x00 and 0xFF", [] { roundTrip({0, 255, 0, 0, 255, 0}); });
    run("encoded bits a multiple of 8 (no padding)", [] {
        // 8 x 'a' with single symbol -> exactly 8 bits
        roundTrip(Bytes(8, 'a'));
        roundTrip(fromString("abababab"));
    });

    // ---------------------------------------------------- normal files
    run("English text", [] {
        roundTrip(fromString(
            "Huffman coding is a lossless data compression algorithm. "
            "The idea is to assign variable-length codes to input characters; "
            "lengths of the assigned codes are based on the frequencies."));
    });
    run("all 256 byte values (binary)", [] {
        Bytes b;
        for (int r = 0; r < 4; ++r)
            for (int i = 0; i < 256; ++i) b.push_back(static_cast<std::uint8_t>(i));
        roundTrip(b);
    });
    run("random binary 200 KB", [] { roundTrip(randomBytes(200000, 7)); });
    run("skewed random (small alphabet) 500 KB", [] {
        roundTrip(randomBytes(500000, 11, 5));
    });
    run("Fibonacci frequencies (very deep tree)", [] {
        // Fibonacci counts give the most unbalanced tree possible.
        Bytes b;
        std::uint64_t f1 = 1, f2 = 1;
        for (int s = 0; s < 25; ++s) {
            b.insert(b.end(), f1, static_cast<std::uint8_t>(s));
            const std::uint64_t n = f1 + f2; f1 = f2; f2 = n;
        }
        roundTrip(b);
        std::array<std::uint64_t, 256> fibFreqs{};
        for (std::uint8_t ch : b) ++fibFreqs[ch];
        const CodeTable fibTable = HuffmanCodeGenerator::generate(HuffmanTree::build(fibFreqs).root());
        CHECK(fibTable.getCode(0).size() == 24);
    });
    run("100 random files of random sizes", [] {
        std::mt19937 rng(42);
        for (int i = 0; i < 100; ++i) {
            const std::size_t n = rng() % 3000;
            roundTrip(randomBytes(n, static_cast<unsigned>(i), 1 + static_cast<int>(rng() % 256)));
        }
    });

    // ------------------------------------------- corrupted / invalid input
    const Bytes good = testenc::encode(fromString("hello huffman, hello world!"));

    run("too small file", [] {
        expectError({'H', 'U', 'F'}, DecompressError::TooSmall);
        expectError({}, DecompressError::TooSmall);
    });
    run("bad magic (not a .huf file)", [&] {
        Bytes b = good; b[0] = 'X';
        expectError(b, DecompressError::BadMagic);
    });
    run("unsupported version", [&] {
        Bytes b = good; b[4] = 9;
        expectError(b, DecompressError::UnsupportedVersion);
    });
    run("invalid paddingBits (> 7)", [&] {
        Bytes b = good; b[5] = 8;
        expectError(b, DecompressError::CorruptHeader);
    });
    run("symbol count > 256", [&] {
        Bytes b = good; b[6] = 0x01; b[7] = 0x01;  // 257
        expectError(b, DecompressError::CorruptHeader);
    });
    run("truncated inside frequency table", [&] {
        Bytes b(good.begin(), good.begin() + CompressedFileHeader::kFixedHeaderSize + 5);
        expectError(b, DecompressError::TruncatedData);
    });
    run("truncated payload", [&] {
        Bytes b = good; b.pop_back();
        expectError(b, DecompressError::TruncatedData);
    });
    run("extra trailing bytes", [&] {
        Bytes b = good; b.push_back(0);
        expectError(b, DecompressError::TrailingData);
    });
    run("frequency sum != original size", [&] {
        Bytes b = good; setU64(b, 8, 9999);
        expectError(b, DecompressError::CorruptHeader);
    });
    run("zero frequency in table", [&] {
        Bytes b = good; setU64(b, CompressedFileHeader::kFixedHeaderSize + 1, 0);
        expectError(b, DecompressError::CorruptHeader);
    });
    run("duplicate / unsorted symbols", [&] {
        Bytes b = good; b[CompressedFileHeader::kFixedHeaderSize + 9] = b[CompressedFileHeader::kFixedHeaderSize];
        expectError(b, DecompressError::CorruptHeader);
    });
    run("encoded bit count tampered", [&] {
        Bytes b = good; setU64(b, 16, 5);
        expectError(b, DecompressError::CorruptHeader);
    });
    run("frequency overflow", [&] {
        Bytes b = good;
        setU64(b, CompressedFileHeader::kFixedHeaderSize + 1, ~0ULL);
        expectError(b, DecompressError::CorruptHeader);
    });
    run("empty-file header inconsistent", [] {
        Bytes b = testenc::encode({});
        setU64(b, 16, 8);
        expectError(b, DecompressError::CorruptHeader);
    });
    run("flipped payload bits are detected", [&] {
        const std::size_t payload_start = static_cast<std::size_t>(parseHeader(good).serializedSize());
        int detected = 0, total = 0;
        for (std::size_t i = payload_start; i < good.size(); ++i) {
            for (int bit = 0; bit < 8; ++bit) {
                Bytes b = good;
                b[i] = static_cast<std::uint8_t>(b[i] ^ (1U << bit));
                ++total;
                try { decompressBuffer(b); } catch (const DecompressionException&) { ++detected; }
            }
        }
        CHECK(detected == total);  // CRC-32 catches every single-bit error
    });
    run("wrong stored checksum", [&] {
        Bytes b = good; b[24] ^= 0xFF;
        expectError(b, DecompressError::ChecksumMismatch);
    });
    run("non-zero padding bits", [] {
        Bytes b = testenc::encode(fromString("abc"));  // 5 bits -> 3 padding
        b.back() |= 0x01;
        expectError(b, DecompressError::CorruptData);
    });
    run("single-symbol file with a '1' bit", [] {
        Bytes b = testenc::encode(Bytes(5, 'q'));
        b.back() |= 0x80;
        expectError(b, DecompressError::CorruptData);
    });
    run("random garbage never crashes", [] {
        std::mt19937 rng(1234);
        for (int i = 0; i < 2000; ++i) {
            Bytes b = randomBytes(rng() % 200, static_cast<unsigned>(i));
            if (b.size() >= 4 && (i % 2 == 0)) { b[0]='H'; b[1]='U'; b[2]='F'; b[3]='F'; }
            if (b.size() >= 6 && (i % 2 == 0)) { b[4]=1; b[5]=0; }
            try { decompressBuffer(b); } catch (const DecompressionException&) {}
        }
    });

    // ----------------------------------------------------- verification
    run("verifyBuffers", [] {
        CHECK(verifyBuffers(fromString("abc"), fromString("abc")).identical);
        const auto d = verifyBuffers(fromString("abc"), fromString("abd"));
        CHECK(!d.identical && d.first_difference == 2);
        const auto s = verifyBuffers(fromString("abc"), fromString("ab"));
        CHECK(!s.identical && s.first_difference == 2);
        CHECK(verifyBuffers({}, {}).identical);
    });

    run("file round trip: decompressFile + verifyFiles", [] {
        const Bytes original = randomBytes(300000, 99, 40);
        const std::string orig = tempPath("orig.bin");
        const std::string huf = tempPath("orig.huf");
        const std::string out = tempPath("restored.bin");
        writeWholeFile(orig, original);
        writeWholeFile(huf, testenc::encode(original));

        const DecompressionStats s = decompressFile(huf, out);
        CHECK(s.restored_size == original.size());
        CHECK(s.checksum_ok);
        CHECK(verifyFiles(orig, out).identical);

        // Modify one byte -> verification reports where.
        Bytes changed = original; changed[123456] ^= 1;
        writeWholeFile(out, changed);
        const VerificationResult v = verifyFiles(orig, out);
        CHECK(!v.identical && v.first_difference == 123456);

        // Size mismatch across chunk boundary.
        changed = original; changed.resize(70000);
        writeWholeFile(out, changed);
        const VerificationResult v2 = verifyFiles(orig, out);
        CHECK(!v2.identical && v2.first_difference == 70000);

        std::remove(orig.c_str()); std::remove(huf.c_str()); std::remove(out.c_str());
    });

    run("corrupted file does NOT create output", [] {
        const std::string huf = tempPath("bad.huf");
        const std::string out = tempPath("should_not_exist.bin");
        std::remove(out.c_str());
        Bytes b = testenc::encode(fromString("some data"));
        b[24] ^= 1;
        writeWholeFile(huf, b);
        bool threw = false;
        try { decompressFile(huf, out); } catch (const DecompressionException&) { threw = true; }
        CHECK(threw);
        std::FILE* f = std::fopen(out.c_str(), "rb");
        CHECK(f == nullptr);
        std::remove(huf.c_str());
    });

    run("missing input file", [] {
        bool threw = false;
        try { decompressFile("does_not_exist.huf", tempPath("x")); }
        catch (const DecompressionException& e) {
            threw = e.code() == DecompressError::FileNotFound;
        }
        CHECK(threw);
    });

    std::cout << "\n" << g_passed << " passed, " << g_failed << " failed\n";
    return g_failed == 0 ? 0 : 1;
}
