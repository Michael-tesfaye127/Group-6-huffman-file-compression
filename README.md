# Member 2: File Handling and Frequency Analysis

## Responsibility

This module reads an input file as binary data and counts how many times each
possible byte value occurs. It supports all file types because it does not
assume that the input is text.

## Files

- `include/FrequencyAnalyzer.h` - public data structure and function declarations.
- `src/FrequencyAnalyzer.cpp` - file reading and byte-frequency implementation.
- `src/main.cpp` - command-line program for testing and JSON output.
- `tests/frequency_analyzer_test.cpp` - basic automated tests.

## Requirements

- A C++17-compatible compiler (GCC, Clang, or MSVC).

## Build the command-line program

From the project root:

```bash
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/FrequencyAnalyzer.cpp src/main.cpp -o frequency_analyzer
```

Run it:

```bash
./frequency_analyzer path/to/input-file
```

On Windows using MinGW:

```bash
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/FrequencyAnalyzer.cpp src/main.cpp -o frequency_analyzer.exe
frequency_analyzer.exe path\\to\\input-file
```

The program prints JSON containing the file size, whether the file is empty,
and the frequency of each byte value that occurs at least once.

## Build and run tests

```bash
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/FrequencyAnalyzer.cpp tests/frequency_analyzer_test.cpp -o frequency_analyzer_test
./frequency_analyzer_test
```

On Windows, run `frequency_analyzer_test.exe` instead.

Expected output:

```text
All frequency analyzer tests passed.
```

## Public interface for integration

Other C++ modules can use:

```cpp
#include "FrequencyAnalyzer.h"

huffman::FrequencyResult result = huffman::analyzeFile("input.bin");
```

The result contains:

- `frequencies`: 256 counters, indexed by byte value (0-255).
- `fileSizeBytes`: total number of bytes read.
- `isEmpty`: true if the file contains zero bytes.

The frequency counters use `std::uint64_t`, as required by the team's technical
agreement. `writeFrequencyJson` can serialize the result for a backend or
visualization workflow.

## Design notes and limitations

- The input is opened with `std::ios::binary`, so text and binary files are
  handled consistently.
- The file is processed in 64 KiB blocks, avoiding loading the entire file
  into memory.
- A missing or unreadable file causes an exception with an explanatory message.
- An empty file is valid input and returns zero frequencies.
- This module only analyzes file bytes. It does not build the Huffman tree,
  generate codes, compress, or decompress files.
- Before merging, confirm the public function and result structure with the
  team so all modules use the same shared interface.
