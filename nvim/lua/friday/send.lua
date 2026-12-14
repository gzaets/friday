-- Send: put "@file#L10-20" into Claude's input, then jump there.
local M = {}

local link -- set in setup()

local function warn(message)
  vim.notify("Friday: " .. message, vim.log.levels.WARN)
end

-- bin/friday stores Claude's pane id in the session option @friday_agent_pane.
local function agent_pane()
  if not vim.env.TMUX or not vim.env.TMUX_PANE then
    return nil, "Neovim isn't running inside Friday's tmux"
  end
  local result = vim
    .system({ "tmux", "show-options", "-qv", "-t", vim.env.TMUX_PANE, "@friday_agent_pane" }, { text = true })
    :wait()
  local pane = vim.trim(result.stdout or "")
  if result.code ~= 0 or pane == "" then
    return nil, "this session has no Claude pane"
  end
  return pane
end

function M.focus_agent()
  local pane, err = agent_pane()
  if not pane then
    warn("can't jump to Claude: " .. err)
    return
  end
  vim.system({ "tmux", "select-pane", "-t", pane }):wait()
end

-- Sends the current file, with `lines` = { lineStart, lineEnd } or nil for all of it.
local function send(lines)
  local buf = vim.api.nvim_get_current_buf()
  if not require("friday.selection").is_file_buffer(buf) then
    warn("this buffer isn't a file")
    return
  end
  if not require("friday.status").claude_connected() then
    warn("Claude isn't connected (yet)")
    return
  end
  local params = { filePath = vim.api.nvim_buf_get_name(buf) }
  if lines then
    params.lineStart, params.lineEnd = lines[1], lines[2]
  end
  link.notify("at_mentioned", params)
  M.focus_agent()
end

-- 1-based and inclusive, as in Vim; the protocol is 0-based and inclusive.
function M.send_lines(first, last)
  send({ first - 1, last - 1 })
end

function M.send_file()
  send(nil)
end

function M.setup(friday_link)
  link = friday_link
  local command = vim.api.nvim_create_user_command
  command("FridaySend", function(args)
    M.send_lines(args.line1, args.line2)
  end, { range = true, desc = "Send lines to Friday" })
  command("FridaySendFile", M.send_file, { desc = "Send the file to Friday" })
  command("FridayFocus", M.focus_agent, { desc = "Jump to Claude's pane" })

  local map = vim.keymap.set
  map("n", "<leader>as", "<cmd>FridaySend<cr>", { desc = "Send line to Friday" })
  -- ":" in Visual mode inserts '<,'>: the selected lines.
  map("x", "<leader>as", ":FridaySend<cr>", { desc = "Send selection to Friday", silent = true })
  map("n", "<leader>af", "<cmd>FridaySendFile<cr>", { desc = "Send file to Friday" })
  map("n", "<leader>aa", "<cmd>FridayFocus<cr>", { desc = "Jump to Friday (Claude)" })
  local has_which_key, which_key = pcall(require, "which-key")
  if has_which_key then
    which_key.add({ { "<leader>a", group = "friday" } })
  end
end

return M
