#include "bridge.hpp"

#include <sys/signalfd.h>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <string>

#include "event_loop.hpp"
#include "file_descriptor.hpp"
#include "lock_file.hpp"
#include "log.hpp"
#include "random_token.hpp"
#include "websocket_server.hpp"

namespace friday {

namespace {

// Shutdown signals arrive as loop input, so destructors still clean up.
std::optional<FileDescriptor> watch_shutdown_signals(EventLoop& loop) {
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    sigaddset(&signals, SIGHUP);
    if (sigprocmask(SIG_BLOCK, &signals, nullptr) != 0) {
        return std::nullopt;
    }
    FileDescriptor fd(signalfd(-1, &signals, SFD_NONBLOCK | SFD_CLOEXEC));
    if (!fd.valid()) {
        return std::nullopt;
    }
    loop.watch(fd.get(), [&loop] {
        log("shutting down");
        loop.stop();
    });
    return fd;
}

Json object_schema(Json properties = Json::object(), Json required = Json::array()) {
    Json schema = {{"type", "object"},
                   {"additionalProperties", false},
                   {"$schema", "http://json-schema.org/draft-07/schema#"}};
    if (!properties.empty()) {
        schema["properties"] = std::move(properties);
    }
    if (!required.empty()) {
        schema["required"] = std::move(required);
    }
    return schema;
}

// A schema of required string arguments: {name, description} pairs.
Json string_arguments(std::initializer_list<std::pair<const char*, const char*>> arguments) {
    Json properties = Json::object();
    Json required = Json::array();
    for (const auto& [name, description] : arguments) {
        properties[name] = {{"type", "string"}, {"description", description}};
        required.push_back(name);
    }
    return object_schema(std::move(properties), std::move(required));
}

// How a tool call is passed on to Neovim.
struct Relay {
    std::optional<int> client; // added to the arguments, for per-client tools
    std::optional<std::chrono::milliseconds> timeout = EditorLink::kRequestTimeout;
    Json fallback = text_result( // when Neovim is away or silent
        Json{{"success", false}, {"message", "Neovim is not connected or did not answer"}}.dump());
};

// A tool that friday.nvim answers; the Bridge only relays.
McpTool editor_tool(EditorLink& editor, std::string name, std::string description,
                    Json input_schema, Relay relay = {}) {
    return McpTool{
        .name = name,
        .description = std::move(description),
        .input_schema = std::move(input_schema),
        .run =
            [&editor, name, relay](const Json& arguments, ToolReply reply) {
                Json params = arguments.is_object() ? arguments : Json::object();
                if (relay.client) {
                    params["client"] = *relay.client;
                }
                editor.request(
                    name, params,
                    [reply, fallback = relay.fallback](std::optional<Json> result) {
                        if (result && result->is_object() && result->contains("content")) {
                            reply(std::move(*result));
                        } else {
                            reply(fallback);
                        }
                    },
                    relay.timeout);
            },
    };
}

void report_clients(EditorLink& editor, const std::map<int, McpSession>& sessions) {
    editor.notify("clients", Json{{"count", static_cast<int>(sessions.size())}});
}

} // namespace

std::vector<McpTool> make_tools(const std::filesystem::path& workspace, EditorLink& editor,
                                int client) {
    std::vector<McpTool> tools;
    tools.push_back(McpTool{
        .name = "getWorkspaceFolders",
        .description = "Get all workspace folders currently open in the IDE",
        .input_schema = object_schema(),
        .run =
            [workspace](const Json&, ToolReply reply) {
                const std::string path = workspace.string();
                const Json folders = Json::array({{
                    {"name", workspace.filename().string()},
                    {"uri", "file://" + path},
                    {"path", path},
                }});
                reply(text_result(
                    Json{{"success", true}, {"folders", folders}, {"rootPath", path}}.dump()));
            },
    });
    tools.push_back(editor_tool(editor, "getCurrentSelection",
                                "Get the current text selection in the editor", object_schema()));
    tools.push_back(editor_tool(editor, "getLatestSelection",
                                "Get the most recent text selection (even if not in the active "
                                "editor)",
                                object_schema()));
    tools.push_back(
        editor_tool(editor, "getOpenEditors", "Get list of currently open files", object_schema()));
    tools.push_back(editor_tool(
        editor, "getDiagnostics", "Get language diagnostics (errors, warnings) from the editor",
        object_schema({{"uri",
                        {{"type", "string"},
                         {"description", "Optional file URI to get diagnostics for. If not "
                                         "provided, gets diagnostics for all open files."}}}})));
    tools.push_back(editor_tool(editor, "checkDocumentDirty",
                                "Check if a document has unsaved changes (is dirty)",
                                string_arguments({{"filePath", "Path to the file to check"}})));
    tools.push_back(editor_tool(editor, "saveDocument", "Save a document with unsaved changes",
                                string_arguments({{"filePath", "Path to the file to save"}})));

    // Review: openDiff waits as long as the Developer needs.
    tools.push_back(editor_tool(
        editor, "openDiff", "Open a diff view comparing old file content with new file content",
        string_arguments({{"old_file_path", "Path to the old file to compare"},
                          {"new_file_path", "Path to the new file to compare"},
                          {"new_file_contents", "Contents for the new file version"},
                          {"tab_name", "Name for the diff tab/view"}}),
        Relay{.client = client,
              .timeout = EditorLink::kNoTimeout,
              .fallback = error_result(
                  "Neovim is not connected, so Friday could not show the proposed edit")}));
    tools.push_back(editor_tool(editor, "close_tab", "Close a tab by name",
                                string_arguments({{"tab_name", "Name of the tab to close"}}),
                                Relay{.client = client, .fallback = text_result("TAB_CLOSED")}));
    tools.push_back(editor_tool(
        editor, "closeAllDiffTabs", "Close all diff tabs in the editor", object_schema(),
        Relay{.client = client, .fallback = text_result("CLOSED_0_DIFF_TABS")}));
    return tools;
}

int run_bridge(const BridgeOptions& options) {
    const std::optional<std::string> token = random_hex_token();
    if (!token) {
        log_errno("getrandom");
        return 1;
    }
    const std::optional<std::filesystem::path> lock_dir = lock_directory();
    if (!lock_dir) {
        log("neither CLAUDE_CONFIG_DIR nor HOME is set");
        return 1;
    }

    EventLoop loop;
    const std::optional<FileDescriptor> signals = watch_shutdown_signals(loop);
    if (!signals) {
        log_errno("signal setup");
        return 1;
    }

    std::map<int, McpSession> sessions;    // one per connected Claude Code
    std::optional<WebSocketServer> server; // created below; the lambdas need its address

    // The lambdas run later, from the loop, so they may refer to `editor`.
    EditorLink editor(loop,
                      EditorLink::Callbacks{
                          .on_connect = [&editor, &sessions] { report_clients(editor, sessions); },
                          .on_notify =
                              [&sessions](const std::string& method, const Json& params) {
                                  for (auto& [id, session] : sessions) {
                                      session.notify(method, params);
                                  }
                              },
                          .on_disconnect = {},
                      });
    if (!options.editor_socket.empty() && !editor.listen(options.editor_socket)) {
        return 1;
    }

    server.emplace(loop, *token,
                   WebSocketServer::Callbacks{
                       .on_connect =
                           [&](int id) {
                               log("Claude Code connected (client " + std::to_string(id) + ")");
                               sessions.emplace(
                                   id, McpSession(make_tools(options.workspace, editor, id),
                                                  [&server, id](std::string text) {
                                                      server->send(id, text);
                                                  }));
                               report_clients(editor, sessions);
                           },
                       .on_message =
                           [&](int id, std::string message) {
                               const auto it = sessions.find(id);
                               if (it != sessions.end()) {
                                   it->second.handle(message);
                               }
                           },
                       .on_disconnect =
                           [&](int id) {
                               log("Claude Code disconnected (client " + std::to_string(id) + ")");
                               sessions.erase(id);
                               // Nobody can answer its diffs any more.
                               editor.notify("client_disconnected", Json{{"client", id}});
                               report_clients(editor, sessions);
                           },
                   });

    const std::optional<std::uint16_t> port = server->listen();
    if (!port) {
        return 1;
    }
    const std::optional<LockFile> lock_file =
        LockFile::create(*lock_dir, LockFileInfo{
                                        .port = *port,
                                        .pid = static_cast<int>(::getpid()),
                                        .workspace_folders = {options.workspace.string()},
                                        .auth_token = *token,
                                    });
    if (!lock_file) {
        return 1;
    }
    log("listening on 127.0.0.1:" + std::to_string(*port) + ", lock file " +
        lock_file->path().string());

    if (!options.ready_file.empty()) { // tells bin/friday we're up
        std::ofstream(options.ready_file) << *port << '\n';
    }
    std::cout << "friday-bridge listening on 127.0.0.1:" << *port << std::endl;

    loop.every(std::chrono::seconds(30), [&server] { server->ping_all(); });
    loop.every(std::chrono::seconds(1), [&editor] { editor.expire_requests(); });

    if (!loop.run()) {
        log_errno("poll");
        return 1;
    }
    return 0; // destructors delete the lock file and the editor socket
}

} // namespace friday
