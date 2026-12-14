#pragma once

#include <filesystem>
#include <vector>

#include "editor_link.hpp"
#include "mcp_session.hpp"

namespace friday {

struct BridgeOptions {
    std::filesystem::path workspace;
    std::filesystem::path ready_file;    // empty: don't write one
    std::filesystem::path editor_socket; // empty: no Neovim link
};

// Runs until a shutdown signal; returns the exit code.
int run_bridge(const BridgeOptions& options);

// The tools for one Claude Code client; most are relayed to Neovim.
std::vector<McpTool> make_tools(const std::filesystem::path& workspace, EditorLink& editor,
                                int client);

} // namespace friday
