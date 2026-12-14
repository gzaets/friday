#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace friday {

// WebSocket frames (RFC 6455 section 5). Byte buffers are std::string.

enum class Opcode : std::uint8_t {
    Continuation = 0x0, // next piece of a fragmented message
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,
};

// Close codes (RFC 6455 section 7.4.1).
inline constexpr std::uint16_t kCloseNormal = 1000;
inline constexpr std::uint16_t kCloseProtocolError = 1002;
inline constexpr std::uint16_t kCloseTooBig = 1009;

struct Frame {
    bool fin = true;
    Opcode opcode = Opcode::Text;
    std::string payload; // already unmasked
};

enum class DecodeStatus {
    Complete,      // `frame` holds one frame; `consumed` bytes were used
    NeedMoreData,  // try again with more bytes
    ProtocolError, // the bytes break the rules; close with `close_code`
};

struct DecodeResult {
    DecodeStatus status = DecodeStatus::NeedMoreData;
    Frame frame;
    std::size_t consumed = 0;
    std::uint16_t close_code = 0;
};

// Client frames must be masked. Over `max_payload`: kCloseTooBig.
DecodeResult decode_client_frame(std::string_view data, std::size_t max_payload);

// One complete, unmasked frame.
std::string encode_server_frame(Opcode opcode, std::string_view payload);

std::string close_payload(std::uint16_t code);

} // namespace friday
