#include "websocket_server.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cerrno>
#include <utility>
#include <vector>

#include "log.hpp"
#include "socket_io.hpp"

namespace friday {

WebSocketServer::WebSocketServer(EventLoop& loop, std::string auth_token, Callbacks callbacks)
    : loop_(loop), auth_token_(std::move(auth_token)), callbacks_(std::move(callbacks)) {}

WebSocketServer::~WebSocketServer() {
    // The loop's callbacks point at this object.
    for (const auto& [id, client] : clients_) {
        loop_.unwatch(client.socket.get());
    }
    if (listener_.valid()) {
        loop_.unwatch(listener_.get());
    }
}

std::optional<std::uint16_t> WebSocketServer::listen() {
    // NONBLOCK: the loop does the waiting. CLOEXEC: children don't inherit it.
    FileDescriptor socket(::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0));
    if (!socket.valid()) {
        log_errno("socket");
        return std::nullopt;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // 127.0.0.1 only: never the network
    address.sin_port = 0;                             // 0 = "any free port"

    // The socket API takes every address type as sockaddr*.
    if (::bind(socket.get(), reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        log_errno("bind");
        return std::nullopt;
    }
    if (::listen(socket.get(), SOMAXCONN) != 0) {
        log_errno("listen");
        return std::nullopt;
    }
    socklen_t length = sizeof(address);
    if (::getsockname(socket.get(), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        log_errno("getsockname");
        return std::nullopt;
    }

    listener_ = std::move(socket);
    loop_.watch(listener_.get(), [this] { accept_clients(); });
    return ntohs(address.sin_port); // network byte order → ours
}

void WebSocketServer::accept_clients() {
    while (true) {
        FileDescriptor socket(
            ::accept4(listener_.get(), nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC));
        if (!socket.valid()) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                log_errno("accept4");
            }
            return;
        }
        const ClientId id = next_id_++;
        const int fd = socket.get();
        clients_.emplace(id, Client{std::move(socket), WebSocketSession(auth_token_), {}, false});
        loop_.watch(fd, [this, id] { read_from(id); });
    }
}

void WebSocketServer::read_from(ClientId id) {
    auto it = clients_.find(id);
    if (it == clients_.end()) {
        return;
    }

    const ReadResult read = read_available(it->second.socket.get());

    Client& client = it->second;
    std::vector<std::string> messages = client.session.receive(read.data);
    client.to_write += client.session.take_output();

    if (!client.connected && client.session.is_open()) {
        client.connected = true;
        if (callbacks_.on_connect) {
            callbacks_.on_connect(id);
        }
    }
    for (std::string& message : messages) {
        if (callbacks_.on_message) {
            callbacks_.on_message(id, std::move(message));
        }
    }

    if (read.peer_gone) {
        drop(id);
    } else {
        flush(id);
    }
}

void WebSocketServer::send(ClientId id, std::string_view text) {
    const auto it = clients_.find(id);
    if (it == clients_.end()) {
        return;
    }
    it->second.session.send_text(text);
    flush(id);
}

void WebSocketServer::ping_all() {
    std::vector<ClientId> ids;
    for (const auto& [id, client] : clients_) {
        ids.push_back(id);
    }
    // flush() may drop clients: loop over a copy of the ids.
    for (ClientId id : ids) {
        const auto it = clients_.find(id);
        if (it != clients_.end() && it->second.session.is_open()) {
            it->second.session.send_ping();
            flush(id);
        }
    }
}

void WebSocketServer::flush(ClientId id) {
    const auto it = clients_.find(id);
    if (it == clients_.end()) {
        return;
    }
    Client& client = it->second;
    client.to_write += client.session.take_output();

    switch (write_pending(client.socket.get(), client.to_write)) {
    case WriteStatus::Done:
        break;
    case WriteStatus::WouldBlock:
        loop_.set_on_writable(client.socket.get(), [this, id] { flush(id); });
        return;
    case WriteStatus::Failed:
        drop(id);
        return;
    }
    loop_.set_on_writable(client.socket.get(), {});
    if (client.session.finished()) {
        drop(id); // everything is sent, including the final Close or error
    }
}

void WebSocketServer::drop(ClientId id) {
    const auto it = clients_.find(id);
    if (it == clients_.end()) {
        return;
    }
    const bool was_connected = it->second.connected;
    loop_.unwatch(it->second.socket.get());
    clients_.erase(it); // closes the socket (FileDescriptor's destructor)
    if (was_connected && callbacks_.on_disconnect) {
        callbacks_.on_disconnect(id);
    }
}

} // namespace friday
