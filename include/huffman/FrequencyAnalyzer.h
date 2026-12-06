#ifndef FREQUENCY_ANALYZER_H
#define FREQUENCY_ANALYZER_H

#include <array>
#include <cstdint>
#include <string>
#include <iosfwd>

namespace huffman {

// A byte can have any value from 0 through 255.
struct FrequencyResult {
    std::array<std::uint64_t, 256> frequencies{};
    std::uint64_t fileSizeBytes = 0;
    bool isEmpty = true;
};

// Reads a file in binary mode and counts the occurrences of every byte.
// Throws std::runtime_error if the file cannot be opened or read.
FrequencyResult analyzeFile(const std::string& filePath);

// Prints the frequency result as JSON to the supplied output stream.
// Only byte values with a non-zero frequency are included.
void writeFrequencyJson(const FrequencyResult& result, std::ostream& output);

} // namespace huffman

#endif // FREQUENCY_ANALYZER_H
