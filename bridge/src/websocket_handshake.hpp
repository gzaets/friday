#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace friday {

// The WebSocket opening handshake (RFC 6455 section 4).

// Real requests are under 1 KiB; the cap bounds buffering.
inline constexpr std::size_t kMaxHandshakeRequestBytes = 8192;

// Length of the complete HTTP request in `received`, if it has all arrived.
std::optional<std::size_t> find_request_end(std::string_view received);

// base64(sha1(key + the RFC's fixed GUID)).
std::string websocket_accept_key(std::string_view client_key);

struct HandshakeOutcome {
    bool accepted = false;
    // 101 when accepted, else an error; then close the connection.
    std::string response;
};

// Needs `auth_token` in x-claude-code-ide-authorization.
HandshakeOutcome answer_handshake(std::string_view request, std::string_view auth_token);

} // namespace friday
