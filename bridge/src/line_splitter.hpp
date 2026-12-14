#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace friday {

// Cuts arbitrary chunks of bytes into '\n'-ended lines.
class LineSplitter {
  public:
    explicit LineSplitter(std::size_t max_line_bytes) : max_line_bytes_(max_line_bytes) {}

    // Returns the lines `data` completes, without their '\n'.
    std::vector<std::string> feed(std::string_view data);

    // A line passed the limit; the stream can't be trusted.
    bool overflowed() const {
        return overflowed_;
    }

    void reset() {
        partial_.clear();
        overflowed_ = false;
    }

  private:
    std::size_t max_line_bytes_;
    std::string partial_;
    bool overflowed_ = false;
};

} // namespace friday
