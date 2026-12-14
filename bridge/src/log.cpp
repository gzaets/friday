#include "log.hpp"

#include <cerrno>
#include <cstring>
#include <iostream>
#include <string>

namespace friday {

void log(std::string_view message) {
    std::cerr << "[friday-bridge] " << message << '\n';
}

void log_errno(std::string_view what) {
    const int error = errno; // before anything changes it
    log(std::string(what) + ": " + std::strerror(error));
}

} // namespace friday
