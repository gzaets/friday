#include "websocket_session.hpp"

#include <optional>
#include <utility>

#include "websocket_handshake.hpp"

namespace friday {

WebSocketSession::WebSocketSession(std::string auth_token) : auth_token_(std::move(auth_token)) {}

std::vector<std::string> WebSocketSession::receive(std::string_view bytes) {
    std::vector<std::string> messages;
    if (state_ == State::Closed) {
        return messages;
    }
    input_ += bytes;

    if (state_ == State::Handshake) {
        const std::optional<std::size_t> end = find_request_end(input_);
        if (!end) {
            if (input_.size() > kMaxHandshakeRequestBytes) {
                output_ += "HTTP/1.1 431 Request Header Fields Too Large\r\n"
                           "Connection: close\r\nContent-Length: 0\r\n\r\n";
                state_ = State::Closed;
            }
            return messages; // wait for the rest of the request
        }
        const HandshakeOutcome outcome =
            answer_handshake(std::string_view(input_).substr(0, *end), auth_token_);
        output_ += outcome.response;
        input_.erase(0, *end);
        if (!outcome.accepted) {
            state_ = State::Closed;
            return messages;
        }
        state_ = State::Open;
    }

    // A partial frame waits in input_ for the next receive().
    while (state_ == State::Open) {
        DecodeResult result = decode_client_frame(input_, kMaxMessageBytes);
        if (result.status == DecodeStatus::NeedMoreData) {
            break;
        }
        if (result.status == DecodeStatus::ProtocolError) {
            close(result.close_code);
            break;
        }
        input_.erase(0, result.consumed);
        handle_frame(std::move(result.frame), messages);
    }
    return messages;
}

void WebSocketSession::handle_frame(Frame frame, std::vector<std::string>& messages) {
    switch (frame.opcode) {
    case Opcode::Ping:
        output_ += encode_server_frame(Opcode::Pong, frame.payload);
        return;
    case Opcode::Pong:
        return; // the answer to our own ping: the client is alive
    case Opcode::Close:
        output_ += encode_server_frame(Opcode::Close, close_payload(kCloseNormal));
        state_ = State::Closed;
        return;
    case Opcode::Text:
    case Opcode::Binary:
        if (in_fragmented_message_) {
            close(kCloseProtocolError); // a new message began before the last ended
            return;
        }
        message_ = std::move(frame.payload);
        message_is_text_ = frame.opcode == Opcode::Text;
        in_fragmented_message_ = !frame.fin;
        break;
    case Opcode::Continuation:
        if (!in_fragmented_message_) {
            close(kCloseProtocolError); // a continuation of nothing
            return;
        }
        if (message_.size() + frame.payload.size() > kMaxMessageBytes) {
            close(kCloseTooBig);
            return;
        }
        message_ += frame.payload;
        in_fragmented_message_ = !frame.fin;
        break;
    }
    if (in_fragmented_message_) {
        return; // more fragments to come
    }
    // MCP is text only. The first fragment says the type; the last is Continuation.
    if (message_is_text_) {
        messages.push_back(std::move(message_));
    }
    message_.clear();
}

void WebSocketSession::send_text(std::string_view text) {
    if (state_ == State::Open) {
        output_ += encode_server_frame(Opcode::Text, text);
    }
}

void WebSocketSession::send_ping() {
    if (state_ == State::Open) {
        output_ += encode_server_frame(Opcode::Ping, "");
    }
}

void WebSocketSession::close(std::uint16_t code) {
    if (state_ == State::Open) {
        output_ += encode_server_frame(Opcode::Close, close_payload(code));
    }
    state_ = State::Closed;
}

std::string WebSocketSession::take_output() {
    return std::exchange(output_, std::string());
}

bool WebSocketSession::is_open() const {
    return state_ == State::Open;
}

bool WebSocketSession::finished() const {
    return state_ == State::Closed;
}

} // namespace friday
