// main_decompress.cpp
// Command-line entry point used by the Flask backend.
// Every command prints exactly ONE JSON object on stdout.
//
// Usage:
//   huffman_decompress decompress <input.huf> <output> [--verify <original>]
//   huffman_decompress verify <file_a> <file_b>
//   huffman_decompress info <input.huf>
//
// Exit codes: 0 = success, 1 = error / verification failed, 2 = bad usage.

#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "decompressor.hpp"

using namespace huffman;

namespace {

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (const char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

std::string hex32(std::uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08x", v);
    return buf;
}

void printVerification(std::ostream& os, const VerificationResult& v) {
    os << "{\"identical\":" << (v.identical ? "true" : "false")
       << ",\"size_a\":" << v.size_a << ",\"size_b\":" << v.size_b;
    if (!v.identical) os << ",\"first_difference\":" << v.first_difference;
    os << ",\"message\":\"" << jsonEscape(v.message) << "\"}";
}

int printError(const std::string& command, const std::string& code,
               const std::string& message) {
    std::cout << "{\"success\":false,\"command\":\"" << jsonEscape(command)
              << "\",\"error_code\":\"" << code << "\",\"error\":\""
              << jsonEscape(message) << "\"}" << std::endl;
    return 1;
}

int usage() {
    std::cout << "{\"success\":false,\"error_code\":\"USAGE\",\"error\":\""
                 "Usage: huffman_decompress decompress <input.huf> <output> "
                 "[--verify <original>] | verify <a> <b> | info <input.huf>"
                 "\"}" << std::endl;
    return 2;
}

int cmdDecompress(int argc, char** argv) {
    if (argc != 4 && argc != 6) return usage();
    std::string original;
    if (argc == 6) {
        if (std::string(argv[4]) != "--verify") return usage();
        original = argv[5];
    }
    const DecompressionStats s = decompressFile(argv[2], argv[3]);

    std::ostringstream os;
    os << "{\"success\":true,\"command\":\"decompress\""
       << ",\"input\":\"" << jsonEscape(argv[2]) << "\""
       << ",\"output\":\"" << jsonEscape(argv[3]) << "\""
       << ",\"compressed_size\":" << s.compressed_size
       << ",\"restored_size\":" << s.restored_size
       << ",\"unique_symbols\":" << s.unique_symbols
       << ",\"crc32\":\"" << hex32(s.crc32) << "\""
       << ",\"checksum_ok\":" << (s.checksum_ok ? "true" : "false")
       << ",\"time_ms\":" << s.elapsed_ms;

    bool ok = true;
    if (!original.empty()) {
        const VerificationResult v = verifyFiles(original, argv[3]);
        ok = v.identical;
        os << ",\"verification\":";
        printVerification(os, v);
    }
    os << "}";
    std::cout << os.str() << std::endl;
    return ok ? 0 : 1;
}

int cmdVerify(int argc, char** argv) {
    if (argc != 4) return usage();
    const VerificationResult v = verifyFiles(argv[2], argv[3]);
    std::cout << "{\"success\":true,\"command\":\"verify\",\"verification\":";
    printVerification(std::cout, v);
    std::cout << "}" << std::endl;
    return v.identical ? 0 : 1;
}

int cmdInfo(int argc, char** argv) {
    if (argc != 3) return usage();
    const std::vector<std::uint8_t> file = readWholeFile(argv[2]);
    const CompressedHeader h = parseHeader(file);
    const std::vector<std::uint32_t> lengths = codeLengths(rebuildTree(h.table));

    std::cout << "{\"success\":true,\"command\":\"info\""
              << ",\"version\":" << static_cast<int>(h.version)
              << ",\"compressed_size\":" << file.size()
              << ",\"original_size\":" << h.original_size
              << ",\"encoded_bits\":" << h.encoded_bits
              << ",\"padding_bits\":" << (8 - h.encoded_bits % 8) % 8
              << ",\"header_size\":" << h.sizeInBytes()
              << ",\"crc32\":\"" << hex32(h.crc32) << "\""
              << ",\"symbols\":[";
    for (std::size_t i = 0; i < h.table.size(); ++i) {
        if (i) std::cout << ",";
        std::cout << "{\"byte\":" << static_cast<int>(h.table[i].symbol)
                  << ",\"frequency\":" << h.table[i].frequency
                  << ",\"code_length\":" << lengths[h.table[i].symbol] << "}";
    }
    std::cout << "]}" << std::endl;
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return usage();
    const std::string command = argv[1];
    try {
        if (command == "decompress") return cmdDecompress(argc, argv);
        if (command == "verify") return cmdVerify(argc, argv);
        if (command == "info") return cmdInfo(argc, argv);
        return usage();
    } catch (const DecompressionException& e) {
        return printError(command, errorCodeName(e.code()), e.what());
    } catch (const std::bad_alloc&) {
        return printError(command, "OUT_OF_MEMORY", "Not enough memory.");
    } catch (const std::exception& e) {
        return printError(command, "INTERNAL_ERROR", e.what());
    }
}
