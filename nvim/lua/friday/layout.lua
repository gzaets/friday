-- Neovim's side of Friday's pane layout (bin/friday-layout).
local M = {}

local function tree_open()
  for _, win in ipairs(vim.api.nvim_list_wins()) do
    if vim.bo[vim.api.nvim_win_get_buf(win)].filetype == "snacks_picker_list" then
      return true
    end
  end
  return false
end

-- Alt+1, through Neovim's server socket. 1: only open, never close.
function M.toggle_tree(open_only)
  if not (open_only == 1 and tree_open()) then
    Snacks.explorer()
  end
  return 0
end

-- Runs friday-layout ACTION PART; false outside Friday's tmux.
function M.run(action, part)
  local root, tmux, pane = vim.env.FRIDAY_ROOT, vim.env.TMUX, vim.env.TMUX_PANE
  if not (root and tmux and pane) then
    return false
  end
  vim.system({ root .. "/bin/friday-layout", vim.split(tmux, ",")[1], action, part, pane })
  return true
end

return M
