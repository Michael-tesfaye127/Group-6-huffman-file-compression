CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -static -Wall -Wextra -Wpedantic
INCLUDES  = -Iinclude
TEST_INC  = -Iinclude -Itests
BUILD     = build

CORE_SRC = \
	src/FrequencyAnalyzer.cpp \
	src/bit_reader.cpp \
	src/bit_writer.cpp \
	src/code_generator.cpp \
	src/code_table.cpp \
	src/compressor.cpp \
	src/crc32.cpp \
	src/decompressor.cpp \
	src/file_format.cpp \
	src/huffman_tree.cpp \
	src/verifier.cpp

CLI_BIN = $(BUILD)/huffman_cli.exe

TEST_BINS = \
	$(BUILD)/test_code_generation_bit_io.exe \
	$(BUILD)/frequency_analyzer_test.exe \
	$(BUILD)/test_huffman_tree.exe \
	$(BUILD)/test_file_compression.exe \
	$(BUILD)/test_decompression.exe \
	$(BUILD)/test_integration.exe

all: cli

cli: $(CLI_BIN)

$(BUILD):
	mkdir -p $(BUILD)

$(CLI_BIN): $(CORE_SRC) src/huffman_cli.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CORE_SRC) src/huffman_cli.cpp -o $@

$(BUILD)/test_code_generation_bit_io.exe: $(CORE_SRC) tests/test_code_generation_bit_io.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(TEST_INC) $(CORE_SRC) tests/test_code_generation_bit_io.cpp -o $@

$(BUILD)/frequency_analyzer_test.exe: $(CORE_SRC) tests/frequency_analyzer_test.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(TEST_INC) $(CORE_SRC) tests/frequency_analyzer_test.cpp -o $@

$(BUILD)/test_huffman_tree.exe: $(CORE_SRC) tests/test_huffman_tree.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(TEST_INC) $(CORE_SRC) tests/test_huffman_tree.cpp -o $@

$(BUILD)/test_file_compression.exe: $(CORE_SRC) tests/test_file_compression.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(TEST_INC) $(CORE_SRC) tests/test_file_compression.cpp -o $@

$(BUILD)/test_decompression.exe: $(CORE_SRC) tests/test_decompression.cpp tests/test_encoder.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(TEST_INC) $(CORE_SRC) tests/test_decompression.cpp -o $@

$(BUILD)/test_integration.exe: $(CORE_SRC) tests/test_integration.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(TEST_INC) $(CORE_SRC) tests/test_integration.cpp -o $@

test: $(TEST_BINS)
	./$(BUILD)/test_code_generation_bit_io.exe
	./$(BUILD)/frequency_analyzer_test.exe
	./$(BUILD)/test_huffman_tree.exe
	./$(BUILD)/test_file_compression.exe
	./$(BUILD)/test_decompression.exe
	./$(BUILD)/test_integration.exe

clean:
	rm -rf $(BUILD)

.PHONY: all cli test clean
