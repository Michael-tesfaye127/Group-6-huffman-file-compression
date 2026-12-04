#include "huffman/code_table.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace huffman {

bool CodeTable::isValidCode(std::string_view code) noexcept {
    if (code.empty()) {
        return false;
    }
    return std::all_of(code.begin(), code.end(), [](char ch) {
        return ch == '0' || ch == '1';
    });
}

void CodeTable::setCode(std::uint8_t byte, std::string code) {
    if (!isValidCode(code)) {
        throw std::invalid_argument("CodeTable::setCode: code must be non-empty and contain only '0' and '1'.");
    }
    if (!present_[byte]) {
        present_[byte] = true;
        ++count_;
    }
    codes_[byte] = std::move(code);
}

bool CodeTable::hasCode(std::uint8_t byte) const noexcept {
    return present_[byte];
}

const std::string& CodeTable::getCode(std::uint8_t byte) const {
    if (!present_[byte]) {
        throw std::out_of_range("CodeTable::getCode: no Huffman code assigned for byte.");
    }
    return codes_[byte];
}

std::optional<std::string_view> CodeTable::findCode(std::uint8_t byte) const noexcept {
    if (!present_[byte]) {
        return std::nullopt;
    }
    return std::string_view{codes_[byte]};
}

void CodeTable::clear() noexcept {
    codes_.fill(std::string{});
    present_.fill(false);
    count_ = 0;
}

std::size_t CodeTable::size() const noexcept {
    return count_;
}

bool CodeTable::empty() const noexcept {
    return count_ == 0;
}

const std::array<std::string, CodeTable::kAlphabetSize>& CodeTable::rawTable() const noexcept {
    return codes_;
}

}  // namespace huffman
