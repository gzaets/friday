#include "websocket_handshake.hpp"

#include <cstdint>
#include <utility>
#include <vector>

#include "base64.hpp"
#include "sha1.hpp"

namespace friday {

namespace {

constexpr std::string_view kWebSocketGuid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
constexpr std::string_view kAuthHeader = "x-claude-code-ide-authorization";

// The name is lowercased: HTTP header names ignore case.
struct Header {
    std::string name;
    std::string value;
};

struct Request {
    std::string method;
    std::string version;
    std::vector<Header> headers;

    std::optional<std::string_view> header(std::string_view name) const {
        for (const Header& h : headers) {
            if (h.name == name) {
                return h.value;
            }
        }
        return std::nullopt;
    }
};

char to_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c - 'A' + 'a');
    }
    return c;
}

std::string lowercase(std::string_view text) {
    std::string result;
    for (char c : text) {
        result += to_lower(c);
    }
    return result;
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
        text.remove_suffix(1);
    }
    return text;
}

// "keep-alive, Upgrade" contains "upgrade", ignoring case.
bool list_contains(std::string_view list, std::string_view token) {
    while (!list.empty()) {
        const std::size_t comma = list.find(',');
        const std::string_view item = trim(list.substr(0, comma));
        if (lowercase(item) == token) {
            return true;
        }
        if (comma == std::string_view::npos) {
            break;
        }
        list.remove_prefix(comma + 1);
    }
    return false;
}

// Constant time, so timing reveals nothing about the token.
bool secrets_equal(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    unsigned char difference = 0;
    for (std::size_t i = 0; i < a.size(); i++) {
        difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    }
    return difference == 0;
}

std::optional<Request> parse_request(std::string_view text) {
    Request request;
    bool first_line = true;
    while (!text.empty()) {
        const std::size_t end = text.find("\r\n");
        if (end == std::string_view::npos) {
            return std::nullopt;
        }
        const std::string_view line = text.substr(0, end);
        text.remove_prefix(end + 2);
        if (line.empty()) {
            return request; // the blank line: end of headers
        }
        if (first_line) {
            // "GET /path HTTP/1.1"
            const std::size_t space1 = line.find(' ');
            const std::size_t space2 = line.rfind(' ');
            if (space1 == std::string_view::npos || space1 == space2) {
                return std::nullopt;
            }
            request.method = std::string(line.substr(0, space1));
            request.version = std::string(line.substr(space2 + 1));
            first_line = false;
        } else {
            // "Name: value"
            const std::size_t colon = line.find(':');
            if (colon == std::string_view::npos || colon == 0) {
                return std::nullopt;
            }
            request.headers.push_back(Header{lowercase(trim(line.substr(0, colon))),
                                             std::string(trim(line.substr(colon + 1)))});
        }
    }
    return std::nullopt; // ran out of text before the blank line
}

HandshakeOutcome refuse(std::string_view status, std::string_view extra_headers = "") {
    std::string response = "HTTP/1.1 ";
    response += status;
    response += "\r\nConnection: close\r\nContent-Length: 0\r\n";
    response += extra_headers;
    response += "\r\n";
    return HandshakeOutcome{false, response};
}

} // namespace

std::optional<std::size_t> find_request_end(std::string_view received) {
    const std::size_t blank_line = received.find("\r\n\r\n");
    if (blank_line == std::string_view::npos) {
        return std::nullopt;
    }
    return blank_line + 4;
}

std::string websocket_accept_key(std::string_view client_key) {
    std::string combined(client_key);
    combined += kWebSocketGuid;
    const std::vector<std::uint8_t> bytes(combined.begin(), combined.end());
    return base64_encode(sha1(bytes));
}

HandshakeOutcome answer_handshake(std::string_view request_text, std::string_view auth_token) {
    const std::optional<Request> parsed = parse_request(request_text);
    if (!parsed) {
        return refuse("400 Bad Request");
    }
    const Request& request = *parsed;

    if (request.method != "GET" || request.version != "HTTP/1.1") {
        return refuse("400 Bad Request");
    }
    const auto upgrade = request.header("upgrade");
    const auto connection = request.header("connection");
    const auto key = request.header("sec-websocket-key");
    if (!upgrade || !list_contains(*upgrade, "websocket") || !connection ||
        !list_contains(*connection, "upgrade") || !key || key->empty()) {
        return refuse("400 Bad Request");
    }
    if (request.header("sec-websocket-version") != "13") {
        // RFC 6455 4.4
        return refuse("426 Upgrade Required", "Sec-WebSocket-Version: 13\r\n");
    }
    const auto token = request.header(kAuthHeader);
    if (!token || !secrets_equal(*token, auth_token)) {
        return refuse("401 Unauthorized");
    }

    std::string response = "HTTP/1.1 101 Switching Protocols\r\n"
                           "Upgrade: websocket\r\n"
                           "Connection: Upgrade\r\n"
                           "Sec-WebSocket-Accept: ";
    response += websocket_accept_key(*key);
    response += "\r\n";
    // Node's "ws" drops the connection if an offered subprotocol goes unanswered.
    if (const auto protocols = request.header("sec-websocket-protocol")) {
        const std::string_view first = trim(protocols->substr(0, protocols->find(',')));
        if (!first.empty()) {
            response += "Sec-WebSocket-Protocol: ";
            response += first;
            response += "\r\n";
        }
    }
    response += "\r\n";
    return HandshakeOutcome{true, response};
}

} // namespace friday
