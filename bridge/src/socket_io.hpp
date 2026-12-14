#pragma once

#include <string>

namespace friday {

// I/O on non-blocking sockets, for both Claude Code and Neovim.

struct ReadResult {
    std::string data;       // everything that was available
    bool peer_gone = false; // closed or failed
};

ReadResult read_available(int fd);

enum class WriteStatus {
    Done,       // `pending` is now empty
    WouldBlock, // retry when writable
    Failed,
};

// Removes what was written from `pending`.
WriteStatus write_pending(int fd, std::string& pending);

} // namespace friday
