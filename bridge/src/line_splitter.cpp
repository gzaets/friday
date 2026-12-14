#include "line_splitter.hpp"

#include <utility>

namespace friday {

std::vector<std::string> LineSplitter::feed(std::string_view data) {
    std::vector<std::string> lines;
    if (overflowed_) {
        return lines;
    }
    while (!data.empty()) {
        const std::size_t newline = data.find('\n');
        if (newline == std::string_view::npos) {
            partial_ += data; // no end yet: keep it for next time
            break;
        }
        partial_ += data.substr(0, newline);
        lines.push_back(std::move(partial_));
        partial_.clear();
        data.remove_prefix(newline + 1);
    }
    if (partial_.size() > max_line_bytes_) {
        overflowed_ = true;
        partial_.clear();
    }
    return lines;
}

} // namespace friday
