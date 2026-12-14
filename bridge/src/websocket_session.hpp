#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "websocket_frame.hpp"

namespace friday {

// One server-side WebSocket connection, "sans-IO": bytes in, bytes out.
class WebSocketSession {
  public:
    // openDiff carries whole files.
    static constexpr std::size_t kMaxMessageBytes = 64 * 1024 * 1024;

    explicit WebSocketSession(std::string auth_token);

    // Returns the text messages these bytes completed.
    std::vector<std::string> receive(std::string_view bytes);

    // Ignored unless open.
    void send_text(std::string_view text);

    void send_ping();

    void close(std::uint16_t code);

    // Bytes to write to the socket; clears the queue.
    std::string take_output();

    // After the handshake, until closing starts.
    bool is_open() const;

    // Close the socket once take_output() is written.
    bool finished() const;

  private:
    enum class State { Handshake, Open, Closed };

    void handle_frame(Frame frame, std::vector<std::string>& messages);

    std::string auth_token_;
    State state_ = State::Handshake;
    std::string input_;   // received bytes not yet used
    std::string output_;  // bytes waiting to be written
    std::string message_; // fragments of a message still arriving
    bool in_fragmented_message_ = false;
    bool message_is_text_ = false;
};

} // namespace friday
