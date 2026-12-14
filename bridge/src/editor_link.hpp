#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "event_loop.hpp"
#include "file_descriptor.hpp"
#include "line_splitter.hpp"
#include "mcp_session.hpp" // for Json

namespace friday {

// JSON lines over a Unix socket to friday.nvim.
// One Neovim at a time: a new connection replaces the old one.
class EditorLink {
  public:
    struct Callbacks {
        std::function<void()> on_connect;
        std::function<void(const std::string& method, const Json& params)> on_notify;
        std::function<void()> on_disconnect;
    };

    static constexpr std::chrono::milliseconds kRequestTimeout{10'000};
    static constexpr std::optional<std::chrono::milliseconds> kNoTimeout = std::nullopt;

    EditorLink(EventLoop& loop, Callbacks callbacks);
    ~EditorLink();

    EditorLink(const EditorLink&) = delete;
    EditorLink& operator=(const EditorLink&) = delete;

    // Replaces a stale socket file.
    bool listen(const std::filesystem::path& socket_path);

    bool connected() const {
        return editor_.valid();
    }

    // Calls `on_reply` once: with the result, or nullopt on failure or timeout.
    void request(const std::string& method, const Json& params,
                 std::function<void(std::optional<Json> result)> on_reply,
                 std::optional<std::chrono::milliseconds> timeout = kRequestTimeout);

    // Dropped if Neovim isn't connected.
    void notify(const std::string& method, const Json& params);

    // Call regularly.
    void expire_requests();

  private:
    struct Pending {
        std::function<void(std::optional<Json>)> on_reply;
        std::optional<std::chrono::steady_clock::time_point> deadline;
    };

    void accept_editor();
    void read_editor();
    void handle_line(const std::string& line);
    void send_line(const Json& message);
    void flush();
    void disconnect();

    EventLoop& loop_;
    Callbacks callbacks_;
    std::filesystem::path socket_path_;
    FileDescriptor listener_;
    FileDescriptor editor_;
    LineSplitter lines_{64 * 1024 * 1024};
    std::string to_write_;
    std::map<std::int64_t, Pending> pending_;
    std::int64_t next_id_ = 1;
};

} // namespace friday
