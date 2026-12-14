#include "socket_io.hpp"

#include <sys/socket.h>

#include <array>
#include <cerrno>

namespace friday {

ReadResult read_available(int fd) {
    ReadResult result;
    std::array<char, 65536> buffer{};
    while (true) {
        const ssize_t n = ::recv(fd, buffer.data(), buffer.size(), 0);
        if (n > 0) {
            result.data.append(buffer.data(), static_cast<std::size_t>(n));
        } else if (n == 0) {
            result.peer_gone = true; // orderly close by the other side
            return result;
        } else if (errno == EINTR) {
            continue;
        } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return result; // nothing more for now
        } else {
            result.peer_gone = true;
            return result;
        }
    }
}

WriteStatus write_pending(int fd, std::string& pending) {
    while (!pending.empty()) {
        // MSG_NOSIGNAL: an error instead of a SIGPIPE that kills the Bridge.
        const ssize_t n = ::send(fd, pending.data(), pending.size(), MSG_NOSIGNAL);
        if (n > 0) {
            // Copies the rest down; fine at these sizes.
            pending.erase(0, static_cast<std::size_t>(n));
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return WriteStatus::WouldBlock;
        } else {
            return WriteStatus::Failed;
        }
    }
    return WriteStatus::Done;
}

} // namespace friday
