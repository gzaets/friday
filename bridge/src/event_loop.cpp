#include "event_loop.hpp"

#include <poll.h>

#include <cerrno>
#include <utility>
#include <vector>

namespace friday {

void EventLoop::watch(int fd, Callback on_readable) {
    watches_[fd].on_readable = std::move(on_readable);
}

void EventLoop::set_on_writable(int fd, Callback on_writable) {
    const auto it = watches_.find(fd);
    if (it != watches_.end()) {
        it->second.on_writable = std::move(on_writable);
    }
}

void EventLoop::unwatch(int fd) {
    watches_.erase(fd);
}

EventLoop::TimerId EventLoop::every(std::chrono::milliseconds interval, Callback callback) {
    const TimerId id = next_timer_id_++;
    timers_.emplace(
        id, Timer{interval, std::chrono::steady_clock::now() + interval, std::move(callback)});
    return id;
}

void EventLoop::cancel(TimerId id) {
    timers_.erase(id);
}

// -1 (forever) with no timers. steady_clock never jumps, unlike wall time.
int EventLoop::milliseconds_until_next_timer() const {
    if (timers_.empty()) {
        return -1;
    }
    auto earliest = timers_.begin()->second.next_due;
    for (const auto& [id, timer] : timers_) {
        if (timer.next_due < earliest) {
            earliest = timer.next_due;
        }
    }
    const auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(
        earliest - std::chrono::steady_clock::now());
    if (wait.count() < 0) {
        return 0;
    }
    return static_cast<int>(wait.count()) + 1; // +1: never wake a hair too early
}

void EventLoop::run_due_timers() {
    const auto now = std::chrono::steady_clock::now();
    // Callbacks may add or cancel timers: snapshot ids, look each up again.
    std::vector<TimerId> ids;
    for (const auto& [id, timer] : timers_) {
        ids.push_back(id);
    }
    for (const TimerId id : ids) {
        const auto it = timers_.find(id);
        if (it != timers_.end() && it->second.next_due <= now) {
            it->second.next_due = now + it->second.interval;
            const Callback callback = it->second.callback; // a copy, as with watches
            callback();
        }
    }
}

void EventLoop::stop() {
    running_ = false;
}

bool EventLoop::run() {
    running_ = true;
    while (running_) {
        std::vector<pollfd> polled;
        for (const auto& [fd, watch] : watches_) {
            short events = POLLIN;
            if (watch.on_writable) {
                events |= POLLOUT;
            }
            polled.push_back(pollfd{fd, events, 0});
        }

        const int ready = ::poll(polled.data(), polled.size(), milliseconds_until_next_timer());
        if (ready < 0) {
            if (errno == EINTR) {
                continue; // interrupted by a signal: just wait again
            }
            return false;
        }
        run_due_timers();

        for (const pollfd& p : polled) {
            if (!running_) {
                break;
            }
            // Look up again (it may be unwatched by now) and call a copy (it
            // may unwatch itself, destroying the original mid-call).
            if (p.revents & (POLLIN | POLLHUP | POLLERR)) {
                const auto it = watches_.find(p.fd);
                if (it != watches_.end() && it->second.on_readable) {
                    const Callback callback = it->second.on_readable;
                    callback();
                }
            }
            if (p.revents & POLLOUT) {
                const auto it = watches_.find(p.fd);
                if (it != watches_.end() && it->second.on_writable) {
                    const Callback callback = it->second.on_writable;
                    callback();
                }
            }
        }
    }
    return true;
}

} // namespace friday
