#pragma once

#include <chrono>
#include <functional>
#include <map>

namespace friday {

// A single-threaded poll() loop. Callbacks must not block.
class EventLoop {
  public:
    using Callback = std::function<void()>;
    using TimerId = int;

    // Also called when fd has closed or failed.
    void watch(int fd, Callback on_readable);

    // Set only while bytes wait to go out, else the loop spins. {} stops it.
    void set_on_writable(int fd, Callback on_writable);

    // Safe inside a callback.
    void unwatch(int fd);

    TimerId every(std::chrono::milliseconds interval, Callback callback);

    // Safe inside any callback. Cancel before the timer's captures die.
    void cancel(TimerId id);

    // run() returns after the current round.
    void stop();

    // False if poll() failed.
    bool run();

  private:
    struct Watch {
        Callback on_readable;
        Callback on_writable;
    };

    struct Timer {
        std::chrono::milliseconds interval;
        std::chrono::steady_clock::time_point next_due;
        Callback callback;
    };

    int milliseconds_until_next_timer() const;
    void run_due_timers();

    std::map<int, Watch> watches_;
    std::map<TimerId, Timer> timers_;
    TimerId next_timer_id_ = 1;
    bool running_ = false;
};

} // namespace friday
