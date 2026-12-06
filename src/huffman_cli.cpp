#include "huffman/FrequencyAnalyzer.h"
#include "huffman/code_generator.hpp"
#include "huffman/code_table.hpp"
#include "huffman/compressor.hpp"
#include "huffman/decompressor.hpp"
#include "huffman/file_format.hpp"
#include "huffman/huffman_tree.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

void appendJsonString(std::ostringstream& out, std::string_view text) {
    out << '"';
    for (unsigned char ch : text) {
        switch (ch) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (ch < 0x20U) {
                    out << "\\u00" << std::uppercase << std::hex
                        << std::setw(2) << std::setfill('0')
                        << static_cast<unsigned int>(ch) << std::dec << std::nouppercase;
                } else {
                    out << static_cast<char>(ch);
                }
                break;
        }
    }
    out << '"';
}

std::string formatByteLabel(std::uint8_t byte) {
    if (byte >= 0x20U && byte <= 0x7EU) {
        return std::string(1, static_cast<char>(byte));
    }
    switch (byte) {
        case '\n': return "\\n";
        case '\r': return "\\r";
        case '\t': return "\\t";
        case '\0': return "\\0";
        default: break;
    }
    std::ostringstream oss;
    oss << "0x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
        << static_cast<unsigned int>(byte);
    return oss.str();
}

std::string formatHexByte(std::uint8_t byte) {
    std::ostringstream oss;
    oss << "0x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
        << static_cast<unsigned int>(byte);
    return oss.str();
}

std::string formatHex32(std::uint32_t value) {
    std::ostringstream oss;
    oss << "0x" << std::uppercase << std::hex << std::setw(8) << std::setfill('0') << value;
    return oss.str();
}

double computeEntropy(const std::array<std::uint64_t, 256>& frequencies,
                      std::uint64_t totalBytes) {
    if (totalBytes == 0U) {
        return 0.0;
    }
    double entropy = 0.0;
    const double total = static_cast<double>(totalBytes);
    for (std::uint64_t count : frequencies) {
        if (count == 0U) {
            continue;
        }
        const double p = static_cast<double>(count) / total;
        entropy -= p * std::log2(p);
    }
    return entropy;
}

void writeFrequenciesAndCodeTableJson(std::ostringstream& out,
                                      const std::array<std::uint64_t, 256>& frequencies,
                                      std::uint64_t totalBytes,
                                      const huffman::CodeTable& codeTable) {
    out << "\"frequencies\":[";
    bool firstFreq = true;
    for (std::size_t i = 0; i < 256; ++i) {
        const std::uint64_t count = frequencies[i];
        if (count == 0U) {
            continue;
        }
        if (!firstFreq) {
            out << ',';
        }
        firstFreq = false;
        const auto byte = static_cast<std::uint8_t>(i);
        const double pct = totalBytes > 0U
            ? (static_cast<double>(count) * 100.0) / static_cast<double>(totalBytes)
            : 0.0;
        out << "{\"byte\":" << i
            << ",\"label\":";
        appendJsonString(out, formatByteLabel(byte));
        out << ",\"hex\":";
        appendJsonString(out, formatHexByte(byte));
        out << ",\"frequency\":" << count
            << ",\"percentage\":" << std::fixed << std::setprecision(4) << pct
            << '}';
    }
    out << "],";

    out << "\"codeTable\":[";
    bool firstCode = true;
    for (std::size_t i = 0; i < 256; ++i) {
        const std::uint64_t count = frequencies[i];
        if (count == 0U) {
            continue;
        }
        const auto byte = static_cast<std::uint8_t>(i);
        const auto codeOpt = codeTable.findCode(byte);
        if (!codeOpt.has_value()) {
            continue;
        }
        if (!firstCode) {
            out << ',';
        }
        firstCode = false;
        out << "{\"byte\":" << i
            << ",\"label\":";
        appendJsonString(out, formatByteLabel(byte));
        out << ",\"hex\":";
        appendJsonString(out, formatHexByte(byte));
        out << ",\"frequency\":" << count
            << ",\"code\":";
        appendJsonString(out, codeOpt.value());
        out << ",\"bitLength\":" << codeOpt.value().size()
            << '}';
    }
    out << "],";
}

void printError(bool jsonMode, std::string_view errorCode, std::string_view message) {
    if (jsonMode) {
        std::ostringstream out;
        out << "{\"ok\":false,\"errorCode\":";
        appendJsonString(out, errorCode);
        out << ",\"error\":";
        appendJsonString(out, message);
        out << "}\n";
        std::cerr << out.str();
    } else {
        std::cerr << "Error [" << errorCode << "]: " << message << '\n';
    }
}

void printUsage() {
    std::cerr << "Usage:\n"
              << "  huffman_cli analyze <input> --json\n"
              << "  huffman_cli compress <input> <output.huf> --json\n"
              << "  huffman_cli decompress <input.huf> <output> --json\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    bool jsonMode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--json") {
            jsonMode = true;
        }
    }

    if (argc < 2) {
        printUsage();
        return 1;
    }

    const std::string_view command(argv[1]);

    try {
        if (command == "analyze") {
            if (argc != 4 || std::string_view(argv[3]) != "--json") {
                printError(jsonMode, "INVALID_ARGS", "Expected: huffman_cli analyze <input> --json");
                return 1;
            }
            const std::string inputPath = argv[2];
            const huffman::FrequencyResult freqRes = huffman::analyzeFile(inputPath);
            const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqRes.frequencies);
            const huffman::CodeTable codeTable = huffman::HuffmanCodeGenerator::generate(tree.root());
            const double entropy = computeEntropy(freqRes.frequencies, freqRes.fileSizeBytes);

            std::ostringstream out;
            out << "{\"ok\":true,\"operation\":\"analyze\""
                << ",\"fileSizeBytes\":" << freqRes.fileSizeBytes
                << ",\"isEmpty\":" << (freqRes.isEmpty ? "true" : "false")
                << ",\"uniqueSymbols\":" << tree.leafCount()
                << ",\"entropyBitsPerByte\":" << std::fixed << std::setprecision(6) << entropy << ',';
            writeFrequenciesAndCodeTableJson(out, freqRes.frequencies, freqRes.fileSizeBytes, codeTable);
            out << "\"tree\":" << tree.toVisualizationJson() << "}\n";
            std::cout << out.str();
            return 0;
        }

        if (command == "compress") {
            if (argc != 5 || std::string_view(argv[4]) != "--json") {
                printError(jsonMode, "INVALID_ARGS", "Expected: huffman_cli compress <input> <output.huf> --json");
                return 1;
            }
            const std::string inputPath = argv[2];
            const std::string outputPath = argv[3];

            const huffman::FrequencyResult freqRes = huffman::analyzeFile(inputPath);
            const huffman::HuffmanTree tree = huffman::HuffmanTree::build(freqRes.frequencies);
            const huffman::CodeTable codeTable = huffman::HuffmanCodeGenerator::generate(tree.root());
            const huffman::CompressionStats stats =
                huffman::Compressor::compressFile(inputPath, outputPath, freqRes.frequencies, codeTable);
            const double entropy = computeEntropy(freqRes.frequencies, freqRes.fileSizeBytes);

            std::ostringstream out;
            out << "{\"ok\":true,\"operation\":\"compress\""
                << ",\"originalSizeBytes\":" << stats.originalSizeBytes
                << ",\"compressedSizeBytes\":" << stats.compressedSizeBytes
                << ",\"headerSizeBytes\":" << stats.headerSizeBytes
                << ",\"payloadSizeBytes\":" << stats.payloadSizeBytes
                << ",\"encodedBits\":" << stats.encodedBits
                << ",\"paddingBits\":" << static_cast<unsigned int>(stats.paddingBits)
                << ",\"compressionRatio\":" << std::fixed << std::setprecision(6) << stats.compressionRatio
                << ",\"spaceSavedPercent\":" << std::fixed << std::setprecision(4) << stats.spaceSavedPercent
                << ",\"executionTimeMs\":" << std::fixed << std::setprecision(3) << stats.executionTimeMs
                << ",\"crc32\":";
            appendJsonString(out, formatHex32(stats.crc32));
            out << ",\"uniqueSymbols\":" << tree.leafCount()
                << ",\"entropyBitsPerByte\":" << std::fixed << std::setprecision(6) << entropy << ',';
            writeFrequenciesAndCodeTableJson(out, freqRes.frequencies, freqRes.fileSizeBytes, codeTable);
            out << "\"tree\":" << tree.toVisualizationJson() << "}\n";
            std::cout << out.str();
            return 0;
        }

        if (command == "decompress") {
            if (argc != 5 || std::string_view(argv[4]) != "--json") {
                printError(jsonMode, "INVALID_ARGS", "Expected: huffman_cli decompress <input.huf> <output> --json");
                return 1;
            }
            const std::string inputPath = argv[2];
            const std::string outputPath = argv[3];

            const auto start = std::chrono::steady_clock::now();
            const std::vector<std::uint8_t> compressed = huffman::readWholeFile(inputPath);
            const huffman::DecompressionResult res = huffman::decompressBuffer(compressed);
            huffman::writeWholeFile(outputPath, res.data);
            const auto end = std::chrono::steady_clock::now();
            const double elapsedMs = std::chrono::duration<double, std::milli>(end - start).count();

            std::array<std::uint64_t, 256> frequencies{};
            for (const auto& entry : res.header.entries) {
                frequencies[entry.symbol] = entry.frequency;
            }
            const huffman::HuffmanTree tree = huffman::HuffmanTree::build(frequencies);
            const huffman::CodeTable codeTable = huffman::HuffmanCodeGenerator::generate(tree.root());
            const double entropy = computeEntropy(frequencies, res.header.originalSize);

            std::ostringstream out;
            out << "{\"ok\":true,\"operation\":\"decompress\""
                << ",\"compressedSizeBytes\":" << res.compressed_size
                << ",\"restoredSizeBytes\":" << res.header.originalSize
                << ",\"headerSizeBytes\":" << res.header.serializedSize()
                << ",\"encodedBits\":" << res.header.encodedBits
                << ",\"paddingBits\":" << static_cast<unsigned int>(res.header.paddingBits)
                << ",\"uniqueSymbols\":" << res.header.entries.size()
                << ",\"crc32\":";
            appendJsonString(out, formatHex32(res.header.crc32));
            out << ",\"checksumOk\":" << (res.checksum_ok ? "true" : "false")
                << ",\"executionTimeMs\":" << std::fixed << std::setprecision(3) << elapsedMs
                << ",\"entropyBitsPerByte\":" << std::fixed << std::setprecision(6) << entropy << ',';
            writeFrequenciesAndCodeTableJson(out, frequencies, res.header.originalSize, codeTable);
            out << "\"tree\":" << tree.toVisualizationJson() << "}\n";
            std::cout << out.str();
            return 0;
        }

        printError(jsonMode, "UNKNOWN_COMMAND", "Unknown command. Use analyze, compress, or decompress.");
        return 1;
    } catch (const huffman::DecompressionException& ex) {
        printError(jsonMode, huffman::errorCodeName(ex.code()), ex.what());
        return 2;
    } catch (const std::exception& ex) {
        printError(jsonMode, "ENGINE_ERROR", ex.what());
        return 2;
    }
}
