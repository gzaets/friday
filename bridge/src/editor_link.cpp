#include "editor_link.hpp"

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <utility>
#include <vector>

#include "log.hpp"
#include "socket_io.hpp"

namespace friday {

EditorLink::EditorLink(EventLoop& loop, Callbacks callbacks)
    : loop_(loop), callbacks_(std::move(callbacks)) {}

EditorLink::~EditorLink() {
    if (editor_.valid()) {
        loop_.unwatch(editor_.get());
    }
    if (listener_.valid()) {
        loop_.unwatch(listener_.get());
        ::unlink(socket_path_.c_str()); // a Unix socket's file outlives the socket
    }
}

bool EditorLink::listen(const std::filesystem::path& socket_path) {
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (socket_path.string().size() >= sizeof(address.sun_path)) {
        log("editor socket path is too long: " + socket_path.string());
        return false;
    }
    std::strncpy(address.sun_path, socket_path.c_str(), sizeof(address.sun_path) - 1);

    FileDescriptor socket(::socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0));
    if (!socket.valid()) {
        log_errno("socket (editor)");
        return false;
    }
    ::unlink(socket_path.c_str()); // left over from a Bridge that crashed
    if (::bind(socket.get(), reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        log_errno("bind " + socket_path.string());
        return false;
    }
    ::chmod(socket_path.c_str(), 0600); // only the user may connect
    if (::listen(socket.get(), 4) != 0) {
        log_errno("listen (editor)");
        return false;
    }
    socket_path_ = socket_path;
    listener_ = std::move(socket);
    loop_.watch(listener_.get(), [this] { accept_editor(); });
    return true;
}

void EditorLink::accept_editor() {
    FileDescriptor socket(
        ::accept4(listener_.get(), nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC));
    if (!socket.valid()) {
        return;
    }
    if (editor_.valid()) {
        log("a new Neovim connected; dropping the old connection");
        disconnect();
    }
    editor_ = std::move(socket);
    lines_.reset();
    to_write_.clear();
    loop_.watch(editor_.get(), [this] { read_editor(); });
    log("Neovim connected");
    if (callbacks_.on_connect) {
        callbacks_.on_connect();
    }
}

void EditorLink::read_editor() {
    if (!editor_.valid()) {
        return;
    }
    const ReadResult read = read_available(editor_.get());
    for (const std::string& line : lines_.feed(read.data)) {
        handle_line(line);
        if (!editor_.valid()) {
            return; // a handler disconnected us
        }
    }
    if (lines_.overflowed()) {
        log("Neovim sent a line over the size limit; disconnecting");
        disconnect();
    } else if (read.peer_gone) {
        disconnect();
    }
}

void EditorLink::handle_line(const std::string& line) {
    const Json message = Json::parse(line, nullptr, false);
    if (message.is_discarded() || !message.is_object() || !message.contains("type") ||
        !message["type"].is_string()) {
        log("ignoring a malformed line from Neovim");
        return;
    }
    const std::string type = message["type"].get<std::string>();

    if (type == "notify") {
        if (message.contains("method") && message["method"].is_string() && callbacks_.on_notify) {
            const Json params = message.contains("params") ? message["params"] : Json::object();
            callbacks_.on_notify(message["method"].get<std::string>(), params);
        }
    } else if (type == "response") {
        if (!message.contains("id") || !message["id"].is_number_integer()) {
            return;
        }
        const auto it = pending_.find(message["id"].get<std::int64_t>());
        if (it == pending_.end()) {
            return; // already timed out
        }
        // Take it out first: it may add to pending_.
        auto on_reply = std::move(it->second.on_reply);
        pending_.erase(it);
        on_reply(message.contains("result") ? std::optional<Json>(message["result"])
                                            : std::nullopt);
    } else if (type == "hello") {
        log("Neovim says hello (pid " +
            (message.contains("pid") ? message["pid"].dump() : std::string("?")) + ")");
    }
}

void EditorLink::request(const std::string& method, const Json& params,
                         std::function<void(std::optional<Json>)> on_reply,
                         std::optional<std::chrono::milliseconds> timeout) {
    if (!editor_.valid()) {
        on_reply(std::nullopt);
        return;
    }
    const std::int64_t id = next_id_++;
    std::optional<std::chrono::steady_clock::time_point> deadline;
    if (timeout) {
        deadline = std::chrono::steady_clock::now() + *timeout;
    }
    pending_.emplace(id, Pending{std::move(on_reply), deadline});
    send_line(Json{{"type", "request"}, {"id", id}, {"method", method}, {"params", params}});
}

void EditorLink::notify(const std::string& method, const Json& params) {
    if (editor_.valid()) {
        send_line(Json{{"type", "notify"}, {"method", method}, {"params", params}});
    }
}

void EditorLink::expire_requests() {
    const auto now = std::chrono::steady_clock::now();
    std::vector<std::function<void(std::optional<Json>)>> expired;
    for (auto it = pending_.begin(); it != pending_.end();) {
        if (it->second.deadline && *it->second.deadline <= now) {
            expired.push_back(std::move(it->second.on_reply));
            it = pending_.erase(it);
        } else {
            ++it;
        }
    }
    // After the loop: callbacks may add to pending_.
    for (auto& on_reply : expired) {
        log("Neovim did not answer in time");
        on_reply(std::nullopt);
    }
}

void EditorLink::send_line(const Json& message) {
    // `replace`: bad UTF-8 becomes U+FFFD instead of throwing.
    to_write_ += message.dump(-1, ' ', false, Json::error_handler_t::replace);
    to_write_ += '\n';
    flush();
}

void EditorLink::flush() {
    if (!editor_.valid()) {
        return;
    }
    switch (write_pending(editor_.get(), to_write_)) {
    case WriteStatus::Done:
        loop_.set_on_writable(editor_.get(), {});
        break;
    case WriteStatus::WouldBlock:
        loop_.set_on_writable(editor_.get(), [this] { flush(); });
        break;
    case WriteStatus::Failed:
        disconnect();
        break;
    }
}

void EditorLink::disconnect() {
    if (!editor_.valid()) {
        return;
    }
    loop_.unwatch(editor_.get());
    editor_ = FileDescriptor(); // closes the socket
    to_write_.clear();
    log("Neovim disconnected");

    // Fail what's unanswered, so Claude Code isn't left waiting.
    std::map<std::int64_t, Pending> failed = std::exchange(pending_, {});
    for (auto& [id, pending] : failed) {
        pending.on_reply(std::nullopt);
    }
    if (callbacks_.on_disconnect) {
        callbacks_.on_disconnect();
    }
}

} // namespace friday
