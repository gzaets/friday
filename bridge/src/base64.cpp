#include "base64.hpp"

#include <string_view>

namespace friday {

constexpr std::string_view kAlphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

char base64_char(std::uint32_t index) {
    return kAlphabet[index];
}

std::uint32_t join_bytes(std::uint8_t b0, std::uint8_t b1, std::uint8_t b2) {
    return (b0 << 16) | (b1 << 8) | b2;
}

// Shift the piece to the bottom, keep 6 bits (0x3F = 111111).
std::uint32_t six_bit_piece(std::uint32_t group, int index) {
    return (group >> (18 - 6 * index)) & 0x3F;
}

std::string encode_group(std::uint8_t b0, std::uint8_t b1, std::uint8_t b2) {
    std::uint32_t group = join_bytes(b0, b1, b2);
    std::string result;
    for (int piece = 0; piece < 4; piece++) {
        result += base64_char(six_bit_piece(group, piece));
    }
    return result;
}

std::string add_padding(std::string chars, int real_bytes) {
    if (real_bytes < 3) {
        chars[3] = '=';
    }
    if (real_bytes < 2) {
        chars[2] = '=';
    }
    return chars;
}

std::uint8_t byte_or_zero(std::span<const std::uint8_t> bytes, std::size_t i) {
    if (i < bytes.size()) {
        return bytes[i];
    }
    return 0;
}

// 3 bytes at a time; the last group may be short.
std::string base64_encode(std::span<const std::uint8_t> bytes) {
    std::string result;
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        std::string group = encode_group(byte_or_zero(bytes, i), byte_or_zero(bytes, i + 1),
                                         byte_or_zero(bytes, i + 2));
        int real_bytes = static_cast<int>(bytes.size() - i);
        if (real_bytes > 3) {
            real_bytes = 3;
        }
        result += add_padding(group, real_bytes);
    }
    return result;
}

} // namespace friday
