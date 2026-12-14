#include "mcp_session.hpp"

#include <utility>

#include "log.hpp"
#include "version.hpp"

namespace friday {

namespace {

// params.value(key, …) throws if params isn't an object; this doesn't.
Json field(const Json& object, std::string_view key) {
    if (!object.is_object()) {
        return nullptr;
    }
    const auto it = object.find(key);
    return it != object.end() ? *it : Json(nullptr);
}

std::string response_text(const Json& id, Json result) {
    return Json{{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}}.dump();
}

} // namespace

Json text_result(std::string text) {
    return Json{{"content", Json::array({Json{{"type", "text"}, {"text", std::move(text)}}})}};
}

Json error_result(std::string text) {
    Json result = text_result(std::move(text));
    result["isError"] = true;
    return result;
}

McpSession::McpSession(std::vector<McpTool> tools, std::function<void(std::string)> send)
    : tools_(std::move(tools)), send_(std::move(send)) {}

void McpSession::handle(std::string_view message) {
    // Returns "discarded" on bad JSON instead of throwing.
    const Json json = Json::parse(message, nullptr, false);
    if (json.is_discarded()) {
        reply_error(nullptr, kParseError, "Parse error");
        return;
    }
    if (!json.is_object()) {
        reply_error(nullptr, kInvalidRequest, "Invalid Request");
        return;
    }
    // A response: the Bridge sends no requests, so ignore it.
    const auto method = json.find("method");
    if (method == json.end()) {
        return;
    }
    const auto id = json.find("id");
    const bool is_request = id != json.end();
    if (!method->is_string() || (is_request && !id->is_string() && !id->is_number())) {
        reply_error(is_request ? *id : Json(nullptr), kInvalidRequest, "Invalid Request");
        return;
    }
    const auto params_it = json.find("params");
    const Json params = params_it != json.end() ? *params_it : Json::object();

    if (is_request) {
        handle_request(*id, method->get<std::string>(), params);
        return;
    }
    if (*method == "ide_connected") {
        log("Claude Code says hello (its pid: " + field(params, "pid").dump() + ")");
    }
}

void McpSession::handle_request(const Json& id, const std::string& method, const Json& params) {
    if (method == "initialize") {
        log("MCP handshake from " + field(params, "clientInfo").dump());
        reply(id, Json{
                      {"protocolVersion", kMcpProtocolVersion},
                      {"capabilities",
                       {
                           {"logging", Json::object()},
                           {"prompts", {{"listChanged", true}}},
                           {"tools", {{"listChanged", true}}},
                       }},
                      {"serverInfo", {{"name", "friday"}, {"version", kVersion}}},
                  });
    } else if (method == "tools/list") {
        Json list = Json::array();
        for (const McpTool& tool : tools_) {
            list.push_back(Json{{"name", tool.name},
                                {"description", tool.description},
                                {"inputSchema", tool.input_schema}});
        }
        reply(id, Json{{"tools", list}});
    } else if (method == "tools/call") {
        call_tool(id, params);
    } else if (method == "prompts/list") {
        reply(id, Json{{"prompts", Json::array()}});
    } else if (method == "ping") {
        reply(id, Json::object());
    } else {
        reply_error(id, kMethodNotFound, "Method not found: " + method);
    }
}

void McpSession::call_tool(const Json& id, const Json& params) {
    if (!params.is_object() || !params.contains("name") || !params["name"].is_string()) {
        reply_error(id, kInvalidParams, "Invalid params: name (a string is required)");
        return;
    }
    const Json arguments = params.contains("arguments") ? params["arguments"] : Json::object();
    if (!arguments.is_object()) {
        reply_error(id, kInvalidParams, "Invalid params: arguments (an object is required)");
        return;
    }
    const std::string name = params["name"].get<std::string>();
    for (const McpTool& tool : tools_) {
        if (tool.name == name) {
            log("tool call: " + name);
            // Copies, not `this`: the session may be gone by the time it replies.
            tool.run(arguments, [send = send_, id](Json result) {
                send(response_text(id, std::move(result)));
            });
            return;
        }
    }
    reply_error(id, kInvalidParams, "Unknown tool: " + name);
}

void McpSession::notify(std::string_view method, Json params) {
    send_(Json{{"jsonrpc", "2.0"}, {"method", method}, {"params", std::move(params)}}.dump());
}

void McpSession::reply(const Json& id, Json result) {
    send_(response_text(id, std::move(result)));
}

void McpSession::reply_error(const Json& id, int code, std::string_view message) {
    send_(Json{{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", code}, {"message", message}}}}
              .dump());
}

} // namespace friday
