#include "websocket_frame.hpp"

namespace friday {

namespace {

std::uint8_t byte_at(std::string_view data, std::size_t i) {
    return static_cast<std::uint8_t>(data[i]);
}

bool is_known_opcode(std::uint8_t value) {
    switch (value) {
    case 0x0:
    case 0x1:
    case 0x2:
    case 0x8:
    case 0x9:
    case 0xA:
        return true;
    default:
        return false;
    }
}

DecodeResult error(std::uint16_t close_code) {
    DecodeResult result;
    result.status = DecodeStatus::ProtocolError;
    result.close_code = close_code;
    return result;
}

} // namespace

DecodeResult decode_client_frame(std::string_view data, std::size_t max_payload) {
    if (data.size() < 2) {
        return DecodeResult{};
    }
    const std::uint8_t b0 = byte_at(data, 0);
    const std::uint8_t b1 = byte_at(data, 1);

    const bool fin = (b0 & 0x80) != 0;
    const bool reserved_bits_set = (b0 & 0x70) != 0;
    const std::uint8_t opcode = b0 & 0x0F;
    const bool masked = (b1 & 0x80) != 0;
    std::uint64_t length = b1 & 0x7F;

    // No extensions were agreed, so reserved bits must be 0.
    if (reserved_bits_set || !is_known_opcode(opcode) || !masked) {
        return error(kCloseProtocolError);
    }
    const bool is_control = opcode >= 0x8;
    // Control frames (close/ping/pong) must be short and never split.
    if (is_control && (!fin || length > 125)) {
        return error(kCloseProtocolError);
    }

    std::size_t header_size = 2;
    if (length == 126) {
        if (data.size() < 4) {
            return DecodeResult{};
        }
        length = (std::uint64_t{byte_at(data, 2)} << 8) | byte_at(data, 3);
        header_size = 4;
    } else if (length == 127) {
        if (data.size() < 10) {
            return DecodeResult{};
        }
        length = 0;
        for (std::size_t i = 2; i < 10; i++) {
            length = (length << 8) | byte_at(data, i);
        }
        header_size = 10;
    }
    if (length > max_payload) {
        return error(kCloseTooBig);
    }

    const std::size_t mask_at = header_size;
    const std::size_t payload_at = mask_at + 4;
    const std::size_t total = payload_at + static_cast<std::size_t>(length);
    if (data.size() < total) {
        return DecodeResult{};
    }

    // XOR with the 4 key bytes in turn.
    DecodeResult result;
    result.status = DecodeStatus::Complete;
    result.consumed = total;
    result.frame.fin = fin;
    result.frame.opcode = static_cast<Opcode>(opcode);
    result.frame.payload.resize(static_cast<std::size_t>(length));
    for (std::size_t i = 0; i < length; i++) {
        const std::uint8_t key = byte_at(data, mask_at + i % 4);
        result.frame.payload[i] = static_cast<char>(byte_at(data, payload_at + i) ^ key);
    }
    return result;
}

std::string encode_server_frame(Opcode opcode, std::string_view payload) {
    std::string frame;
    frame += static_cast<char>(0x80 | static_cast<std::uint8_t>(opcode)); // FIN + opcode
    const std::uint64_t length = payload.size();
    if (length <= 125) {
        frame += static_cast<char>(length);
    } else if (length <= 0xFFFF) {
        frame += static_cast<char>(126);
        frame += static_cast<char>(length >> 8);
        frame += static_cast<char>(length & 0xFF);
    } else {
        frame += static_cast<char>(127);
        for (int shift = 56; shift >= 0; shift -= 8) {
            frame += static_cast<char>((length >> shift) & 0xFF);
        }
    }
    frame += payload;
    return frame;
}

std::string close_payload(std::uint16_t code) {
    std::string payload;
    payload += static_cast<char>(code >> 8);
    payload += static_cast<char>(code & 0xFF);
    return payload;
}

} // namespace friday
