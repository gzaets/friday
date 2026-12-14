#pragma once

#include <string_view>

namespace friday {

// Writes "[friday-bridge] message" to stderr.
void log(std::string_view message);

// Adds errno's reason: "bind: Address already in use".
void log_errno(std::string_view what);

} // namespace friday
