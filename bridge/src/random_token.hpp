#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace friday {

// Secure random bytes as lowercase hex. 16 bytes, like Claude Code's tokens.
std::optional<std::string> random_hex_token(std::size_t byte_count = 16);

} // namespace friday
