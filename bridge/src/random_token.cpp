#include "random_token.hpp"

#include <sys/random.h>

#include <cstdint>
#include <string_view>
#include <vector>

namespace friday {

std::optional<std::string> random_hex_token(std::size_t byte_count) {
    std::vector<std::uint8_t> bytes(byte_count);
    // The kernel's secure generator; rand() is predictable.
    std::size_t filled = 0;
    while (filled < bytes.size()) {
        const ssize_t n = ::getrandom(bytes.data() + filled, bytes.size() - filled, 0);
        if (n < 0) {
            return std::nullopt;
        }
        filled += static_cast<std::size_t>(n);
    }

    constexpr std::string_view kHex = "0123456789abcdef";
    std::string token;
    for (std::uint8_t byte : bytes) {
        token += kHex[byte >> 4];
        token += kHex[byte & 0x0F];
    }
    return token;
}

} // namespace friday
