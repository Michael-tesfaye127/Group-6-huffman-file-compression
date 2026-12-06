#include "huffman/FrequencyAnalyzer.h"

#include <cassert>
#include <fstream>
#include <iostream>
#include <stdexcept>

int main() {
    const char* testFile = "frequency_test_input.bin";

    // Test repeated text bytes: A appears 3 times, B appears 2 times.
    {
        std::ofstream output(testFile, std::ios::binary);
        output << "AAABB";
    }

    const huffman::FrequencyResult result = huffman::analyzeFile(testFile);

    assert(result.fileSizeBytes == 5);
    assert(!result.isEmpty);
    assert(result.frequencies[static_cast<unsigned char>('A')] == 3);
    assert(result.frequencies[static_cast<unsigned char>('B')] == 2);
    assert(result.frequencies[static_cast<unsigned char>('C')] == 0);

    // Test binary data, including 0 and 255.
    {
        const unsigned char bytes[] = {0, 255, 0, 128};
        std::ofstream output(testFile, std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    }

    const huffman::FrequencyResult binaryResult =
        huffman::analyzeFile(testFile);

    assert(binaryResult.fileSizeBytes == 4);
    assert(binaryResult.frequencies[0] == 2);
    assert(binaryResult.frequencies[255] == 1);
    assert(binaryResult.frequencies[128] == 1);

    // Test empty file.
    {
        std::ofstream output(testFile, std::ios::binary | std::ios::trunc);
    }

    const huffman::FrequencyResult emptyResult =
        huffman::analyzeFile(testFile);

    assert(emptyResult.fileSizeBytes == 0);
    assert(emptyResult.isEmpty);

    std::remove(testFile);
    std::cout << "All frequency analyzer tests passed.\n";
    return 0;
}
