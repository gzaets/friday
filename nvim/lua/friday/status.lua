-- Friday's lualine component (lua/plugins/friday.lua).
local M = {}

local state = {
  linked = false, -- to friday-bridge
  clients = 0, -- Claude Code connections
}

local labels = { ok = "Friday", waiting = "Friday: waiting for Claude", offline = "Friday: offline" }

-- Only in Neovims started by `friday`.
function M.active()
  local socket = vim.env.FRIDAY_BRIDGE_SOCKET
  return socket ~= nil and socket ~= ""
end

function M.claude_connected()
  return state.linked and state.clients > 0
end

local function reviews()
  return require("friday.diff").pending_count()
end

local function connection()
  if not state.linked then
    return "offline"
  elseif state.clients == 0 then
    return "waiting"
  end
  return "ok"
end

function M.text()
  local text = labels[connection()]
  local n = reviews()
  if n > 0 then
    text = text .. " · " .. n .. (n == 1 and " review" or " reviews")
  end
  return "󰚩 " .. text
end

function M.color()
  local p = require("friday.theme").palette()
  local colors = { ok = p.ansi[10], waiting = p.ansi[11], offline = p.ansi[9] }
  return { fg = reviews() > 0 and p.accent or colors[connection()] }
end

-- Redraw now, not at lualine's next tick.
function M.refresh()
  vim.schedule(function()
    local ok, lualine = pcall(require, "lualine")
    if ok then
      pcall(lualine.refresh)
    end
  end)
end

function M.setup(link)
  link.on_connect(function()
    state.linked = true
    M.refresh()
  end)
  link.on_disconnect(function()
    state.linked = false
    state.clients = 0
    M.refresh()
  end)
  link.on_notify("clients", function(params)
    state.clients = tonumber(params.count) or 0
    M.refresh()
  end)
end

return M
