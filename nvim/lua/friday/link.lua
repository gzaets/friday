-- JSON lines to friday-bridge over a Unix socket. Reconnects.
local M = {}

local mcp = require("friday.mcp")

local uv = vim.uv
local RETRY_MS = 500

local state = {
  path = nil,
  pipe = nil,
  connected = false,
  connecting = false,
  buffer = "", -- received bytes not yet ending in "\n"
  retry_timer = nil,
  handlers = {}, -- method -> function(params, reply)
  notify_handlers = {}, -- method -> function(params)
  on_connect = {},
  on_disconnect = {},
  generation = 0, -- counts connections; replies to an older one are dropped
}

local function close_pipe()
  local was_connected = state.connected
  if state.pipe and not state.pipe:is_closing() then
    state.pipe:close()
  end
  state.pipe = nil
  state.connected = false
  if was_connected then
    for _, fn in ipairs(state.on_disconnect) do
      pcall(fn)
    end
  end
end

local schedule_retry -- defined below; connect and retry call each other

-- Dropped if not connected.
function M.send(message)
  if not state.connected then
    return
  end
  pcall(state.pipe.write, state.pipe, vim.json.encode(message) .. "\n")
end

function M.notify(method, params)
  M.send({ type = "notify", method = method, params = params })
end

-- `handler(params)` returns an MCP tool result.
function M.on_request(method, handler)
  state.handlers[method] = function(params, reply)
    reply(handler(params))
  end
end

-- `handler(params, reply)` calls reply(result) once, maybe later.
function M.on_request_async(method, handler)
  state.handlers[method] = handler
end

function M.on_notify(method, handler)
  state.notify_handlers[method] = handler
end

function M.on_connect(fn)
  table.insert(state.on_connect, fn)
end

function M.on_disconnect(fn)
  table.insert(state.on_disconnect, fn)
end

function M.is_connected()
  return state.connected
end

local function handle_line(line)
  local ok, message = pcall(vim.json.decode, line)
  if not ok or type(message) ~= "table" then
    return
  end
  local params = type(message.params) == "table" and message.params or {}

  if message.type == "notify" then
    local handler = state.notify_handlers[message.method]
    if handler then
      pcall(handler, params)
    end
    return
  end
  if message.type ~= "request" then
    return
  end

  -- One response per request, and only on the connection it came from.
  local generation = state.generation
  local answered = false
  local function reply(result)
    if answered or generation ~= state.generation then
      return
    end
    answered = true
    M.send({ type = "response", id = message.id, result = result })
  end

  local handler = state.handlers[message.method]
  if not handler then
    reply(mcp.json({ success = false, message = "Unknown request: " .. tostring(message.method) }))
    return
  end
  local handled, err = pcall(handler, params, reply)
  if not handled then
    reply(mcp.json({ success = false, message = "friday.nvim error: " .. tostring(err) }))
  end
end

-- libuv callbacks can't use most of the API: hand off with vim.schedule.
local function on_data(err, data)
  vim.schedule(function()
    if err or not data then -- the Bridge closed or failed
      close_pipe()
      schedule_retry()
      return
    end
    state.buffer = state.buffer .. data
    while true do
      local newline = state.buffer:find("\n", 1, true)
      if not newline then
        break
      end
      local line = state.buffer:sub(1, newline - 1)
      state.buffer = state.buffer:sub(newline + 1)
      handle_line(line)
    end
  end)
end

local function connect()
  if state.connected or state.connecting or not state.path then
    return
  end
  state.connecting = true
  local pipe = uv.new_pipe(false)
  pipe:connect(state.path, function(err)
    vim.schedule(function()
      state.connecting = false
      if err then
        pipe:close()
        schedule_retry()
        return
      end
      state.pipe = pipe
      state.connected = true
      state.generation = state.generation + 1
      state.buffer = ""
      pipe:read_start(on_data)
      M.send({ type = "hello", pid = vim.fn.getpid() })
      for _, fn in ipairs(state.on_connect) do
        pcall(fn)
      end
    end)
  end)
end

schedule_retry = function()
  if not state.retry_timer then
    state.retry_timer = uv.new_timer()
  end
  state.retry_timer:stop()
  state.retry_timer:start(RETRY_MS, 0, vim.schedule_wrap(connect))
end

function M.start(path)
  state.path = path
  connect()
  vim.api.nvim_create_autocmd("VimLeavePre", {
    group = vim.api.nvim_create_augroup("friday_link", { clear = true }),
    callback = M.stop,
  })
end

function M.stop()
  state.path = nil
  if state.retry_timer then
    state.retry_timer:stop()
  end
  close_pipe()
end

return M
