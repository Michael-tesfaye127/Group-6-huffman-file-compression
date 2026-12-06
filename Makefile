# Member 6 - File Decompression and Verification
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wconversion
INCLUDES  = -Iinclude
LIB_SRC   = src/decompressor.cpp src/verifier.cpp src/crc32.cpp
BUILD     = build

all: $(BUILD)/huffman_decompress $(BUILD)/test_decompression

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/huffman_decompress: $(LIB_SRC) src/main_decompress.cpp include/*.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LIB_SRC) src/main_decompress.cpp -o $@

$(BUILD)/test_decompression: $(LIB_SRC) tests/test_decompression.cpp tests/test_encoder.hpp include/*.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -Itests $(LIB_SRC) tests/test_decompression.cpp -o $@

test: $(BUILD)/test_decompression
	cd $(BUILD) && ./test_decompression

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
