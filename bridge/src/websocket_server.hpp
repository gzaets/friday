#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "event_loop.hpp"
#include "file_descriptor.hpp"
#include "websocket_session.hpp"

namespace friday {

// Socket I/O for WebSocket clients on 127.0.0.1; the protocol is in the session.
class WebSocketServer {
  public:
    using ClientId = int;

    struct Callbacks {
        std::function<void(ClientId)> on_connect; // handshake completed
        std::function<void(ClientId, std::string)> on_message;
        std::function<void(ClientId)> on_disconnect; // only for clients that connected
    };

    WebSocketServer(EventLoop& loop, std::string auth_token, Callbacks callbacks);
    ~WebSocketServer();

    WebSocketServer(const WebSocketServer&) = delete;
    WebSocketServer& operator=(const WebSocketServer&) = delete;

    // Returns the free port the kernel picked.
    std::optional<std::uint16_t> listen();

    // Unknown ids are ignored.
    void send(ClientId id, std::string_view text);

    // Keeps idle connections alive.
    void ping_all();

  private:
    struct Client {
        FileDescriptor socket;
        WebSocketSession session;
        std::string to_write; // bytes the socket didn't accept yet
        bool connected = false;
    };

    void accept_clients();
    void read_from(ClientId id);
    void flush(ClientId id);
    void drop(ClientId id);

    EventLoop& loop_;
    std::string auth_token_;
    Callbacks callbacks_;
    FileDescriptor listener_;
    std::map<ClientId, Client> clients_;
    ClientId next_id_ = 1;
};

} // namespace friday
