// friday-bridge: connects Claude Code to Neovim. See bridge.cpp.
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>

#include "bridge.hpp"
#include "version.hpp"

namespace {

std::optional<friday::BridgeOptions> parse_options(std::span<char*> args) {
    friday::BridgeOptions options;
    options.workspace = std::filesystem::current_path();
    for (std::size_t i = 1; i < args.size(); i++) {
        const std::string_view arg = args[i];
        const bool has_value = i + 1 < args.size();
        if (arg == "--workspace" && has_value) {
            options.workspace = std::filesystem::absolute(args[++i]);
        } else if (arg == "--ready-file" && has_value) {
            options.ready_file = args[++i];
        } else if (arg == "--editor-socket" && has_value) {
            options.editor_socket = args[++i];
        } else {
            std::cerr << "usage: friday-bridge [--version] [--workspace DIR] [--ready-file FILE] "
                         "[--editor-socket PATH]\n";
            return std::nullopt;
        }
    }
    return options;
}

} // namespace

int main(int argc, char** argv) {
    const std::span<char*> args(argv, static_cast<std::size_t>(argc));
    if (args.size() > 1 && std::string_view(args[1]) == "--version") {
        std::cout << friday::version_banner() << '\n';
        return 0;
    }
    const std::optional<friday::BridgeOptions> options = parse_options(args);
    if (!options) {
        return 2;
    }
    return friday::run_bridge(*options);
}
