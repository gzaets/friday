#include "version.hpp"

namespace friday {

std::string version_banner() {
    return "friday-bridge " + std::string(kVersion);
}

} // namespace friday
