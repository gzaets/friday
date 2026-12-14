#include "sha1.hpp"

#include <bit>
#include <vector>

namespace friday {

namespace {

std::uint32_t read_big_endian_32(std::span<const std::uint8_t> bytes, std::size_t at) {
    return (std::uint32_t{bytes[at]} << 24) | (std::uint32_t{bytes[at + 1]} << 16) |
           (std::uint32_t{bytes[at + 2]} << 8) | std::uint32_t{bytes[at + 3]};
}

// 0x80, zeros, then the bit length: whole 64-byte blocks.
std::vector<std::uint8_t> pad_message(std::span<const std::uint8_t> data) {
    std::vector<std::uint8_t> padded(data.begin(), data.end());
    padded.push_back(0x80);
    while (padded.size() % 64 != 56) {
        padded.push_back(0x00);
    }
    const std::uint64_t bit_length = std::uint64_t{data.size()} * 8;
    for (int shift = 56; shift >= 0; shift -= 8) {
        padded.push_back(static_cast<std::uint8_t>(bit_length >> shift));
    }
    return padded;
}

} // namespace

std::array<std::uint8_t, 20> sha1(std::span<const std::uint8_t> data) {
    // Initial values fixed by the standard.
    std::array<std::uint32_t, 5> h = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};

    const std::vector<std::uint8_t> padded = pad_message(data);

    for (std::size_t block = 0; block < padded.size(); block += 64) {
        // Expand the block's 16 words into 80.
        std::array<std::uint32_t, 80> w{};
        for (std::size_t i = 0; i < 16; i++) {
            w[i] = read_big_endian_32(padded, block + i * 4);
        }
        for (std::size_t i = 16; i < 80; i++) {
            w[i] = std::rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }

        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];

        // Four stages of 20 rounds, each with its own f and k.
        for (std::size_t i = 0; i < 80; i++) {
            std::uint32_t f = 0;
            std::uint32_t k = 0;
            if (i < 20) {
                f = (b & c) | (~b & d);
                k = 0x5A827999;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }
            // Unsigned overflow wraps at 2^32, as SHA-1 wants.
            const std::uint32_t temp = std::rotl(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = std::rotl(b, 30);
            b = a;
            a = temp;
        }

        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
    }

    std::array<std::uint8_t, 20> digest{};
    for (std::size_t i = 0; i < 5; i++) {
        digest[i * 4 + 0] = static_cast<std::uint8_t>(h[i] >> 24);
        digest[i * 4 + 1] = static_cast<std::uint8_t>(h[i] >> 16);
        digest[i * 4 + 2] = static_cast<std::uint8_t>(h[i] >> 8);
        digest[i * 4 + 3] = static_cast<std::uint8_t>(h[i]);
    }
    return digest;
}

} // namespace friday
