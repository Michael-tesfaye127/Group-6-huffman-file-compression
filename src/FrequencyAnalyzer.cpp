#include "huffman/FrequencyAnalyzer.h"

#include <fstream>
#include <iomanip>
#include <ostream>
#include <stdexcept>

namespace huffman {

FrequencyResult analyzeFile(const std::string& filePath) {
    if (filePath.empty()) {
        throw std::invalid_argument("The file path must not be empty.");
    }

    std::ifstream input(filePath, std::ios::binary);
    if (!input.is_open()) {
        throw std::runtime_error("Could not open input file: " + filePath);
    }

    FrequencyResult result;
    char buffer[64 * 1024];

    // Read fixed-size blocks so large files do not need to fit in memory.
    while (input) {
        input.read(buffer, sizeof(buffer));
        const std::streamsize bytesRead = input.gcount();

        for (std::streamsize i = 0; i < bytesRead; ++i) {
            const auto byteValue =
                static_cast<unsigned char>(buffer[i]);

            ++result.frequencies[byteValue];
            ++result.fileSizeBytes;
        }
    }

    // A normal end-of-file sets eofbit/failbit. badbit indicates an I/O error.
    if (input.bad()) {
        throw std::runtime_error("An error occurred while reading: " + filePath);
    }

    result.isEmpty = (result.fileSizeBytes == 0);
    return result;
}

void writeFrequencyJson(const FrequencyResult& result, std::ostream& output) {
    output << "{\n";
    output << "  \"file_size_bytes\": " << result.fileSizeBytes << ",\n";
    output << "  \"is_empty\": " << (result.isEmpty ? "true" : "false") << ",\n";
    output << "  \"frequencies\": {\n";

    bool first = true;
    for (std::size_t byteValue = 0; byteValue < result.frequencies.size(); ++byteValue) {
        const std::uint64_t count = result.frequencies[byteValue];
        if (count == 0) {
            continue;
        }

        if (!first) {
            output << ",\n";
        }

        output << "    \"" << byteValue << "\": " << count;
        first = false;
    }

    output << "\n  }\n";
    output << "}\n";
}

} // namespace huffman
