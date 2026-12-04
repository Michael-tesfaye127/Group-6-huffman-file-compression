#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace huffman {

/**
 * @brief Maps each possible byte value (0-255) to its binary Huffman code.
 *
 * Codes are stored as strings of '0' and '1' characters, supporting arbitrary
 * Huffman tree depths (up to 255 bits for 256-symbol alphabets) without
 * fixed-width integer overflow.
 */
class CodeTable {
public:
    static constexpr std::size_t kAlphabetSize = 256;

    CodeTable() = default;

    /**
     * @brief Assigns a binary Huffman code to a byte symbol.
     * @param byte The byte value (0-255).
     * @param code Non-empty string consisting exclusively of '0' and '1'.
     * @throws std::invalid_argument if code is empty or contains invalid characters.
     */
    void setCode(std::uint8_t byte, std::string code);

    /**
     * @brief Checks whether a code has been assigned for the given byte.
     */
    bool hasCode(std::uint8_t byte) const noexcept;

    /**
     * @brief Retrieves the binary Huffman code for a byte.
     * @throws std::out_of_range if no code is assigned for the byte.
     */
    const std::string& getCode(std::uint8_t byte) const;

    /**
     * @brief Non-throwing lookup for a byte's Huffman code.
     * @return The code string if present, or std::nullopt otherwise.
     */
    std::optional<std::string_view> findCode(std::uint8_t byte) const noexcept;

    /**
     * @brief Removes all assigned codes from the table.
     */
    void clear() noexcept;

    /**
     * @brief Returns the number of byte symbols with assigned codes (0-256).
     */
    std::size_t size() const noexcept;

    /**
     * @brief Returns true if no codes are stored in the table.
     */
    bool empty() const noexcept;

    /**
     * @brief Provides read-only access to the underlying 256-entry code array.
     *        Unassigned entries are empty strings.
     */
    const std::array<std::string, kAlphabetSize>& rawTable() const noexcept;

    /**
     * @brief Validates that a string is a non-empty binary code ('0'/'1' only).
     */
    static bool isValidCode(std::string_view code) noexcept;

private:
    std::array<std::string, kAlphabetSize> codes_{};
    std::array<bool, kAlphabetSize> present_{};
    std::size_t count_{0};
};

}  // namespace huffman
