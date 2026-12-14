#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace friday {

// SHA-1 (FIPS 180-4). Not for security: only the WebSocket handshake needs it.
std::array<std::uint8_t, 20> sha1(std::span<const std::uint8_t> data);

} // namespace friday
