#include "FrequencyAnalyzer.h"

#include <exception>
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: frequency_analyzer <input-file>\n";
        return 1;
    }

    try {
        const huffman::FrequencyResult result =
            huffman::analyzeFile(argv[1]);

        huffman::writeFrequencyJson(result, std::cout);
    } catch (const std::exception& error) {
        std::cerr << "Frequency analysis failed: " << error.what() << '\n';
        return 2;
    }

    return 0;
}
