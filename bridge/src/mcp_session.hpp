#pragma once

#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace friday {

using Json = nlohmann::json;

// Called once with the tool's result, maybe much later (openDiff).
using ToolReply = std::function<void(Json result)>;

struct McpTool {
    std::string name;
    std::string description;
    Json input_schema;
    std::function<void(const Json& arguments, ToolReply reply)> run;
};

// MCP (JSON-RPC 2.0) with one client. Does no I/O: output goes to `send`.
class McpSession {
  public:
    McpSession(std::vector<McpTool> tools, std::function<void(std::string)> send);

    void handle(std::string_view message);

    void notify(std::string_view method, Json params);

  private:
    void handle_request(const Json& id, const std::string& method, const Json& params);
    void call_tool(const Json& id, const Json& params);
    void reply(const Json& id, Json result);
    void reply_error(const Json& id, int code, std::string_view message);

    std::vector<McpTool> tools_;
    std::function<void(std::string)> send_;
};

// JSON-RPC error codes.
inline constexpr int kParseError = -32700;
inline constexpr int kInvalidRequest = -32600;
inline constexpr int kMethodNotFound = -32601;
inline constexpr int kInvalidParams = -32602;

// Same as claudecode.nvim, which Claude Code accepts.
inline constexpr std::string_view kMcpProtocolVersion = "2024-11-05";

// {"content":[{"type":"text","text":…}]}, the shape every IDE tool uses.
Json text_result(std::string text);
// The same, marked "isError".
Json error_result(std::string text);

} // namespace friday
