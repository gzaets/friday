#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace friday {

// RFC 4648 base64 with '=' padding: {'M', 'a', 'n'} -> "TWFu".
std::string base64_encode(std::span<const std::uint8_t> bytes);

// The steps of base64_encode, each tested on its own.

// 0 -> 'A', 63 -> '/'.
char base64_char(std::uint32_t index);

// Three bytes as one 24-bit number, b0 first.
std::uint32_t join_bytes(std::uint8_t b0, std::uint8_t b1, std::uint8_t b2);

// One of the four 6-bit pieces of a group; 0 is the leftmost.
std::uint32_t six_bit_piece(std::uint32_t group, int index);

// Three bytes as four characters, unpadded.
std::string encode_group(std::uint8_t b0, std::uint8_t b1, std::uint8_t b2);

// '=' for characters made only of missing bytes. real_bytes: 1 to 3.
std::string add_padding(std::string chars, int real_bytes);

// bytes[i], or 0 past the end.
std::uint8_t byte_or_zero(std::span<const std::uint8_t> bytes, std::size_t i);

} // namespace friday
