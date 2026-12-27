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

-- Windows showing files: not the tree, not floating.
local function file_windows()
  return vim.tbl_filter(function(win)
    local buf = vim.api.nvim_win_get_buf(win)
    return vim.api.nvim_win_get_config(win).relative == "" and vim.bo[buf].buftype == ""
  end, vim.api.nvim_tabpage_list_wins(0))
end

-- The most recently used open file that isn't buf.
local function other_file(buf)
  local best
  for _, info in ipairs(vim.fn.getbufinfo({ buflisted = 1 })) do
    if info.bufnr ~= buf and info.name ~= "" and vim.bo[info.bufnr].buftype == "" then
      if not best or info.lastused > best.lastused then
        best = info
      end
    end
  end
  return best and best.bufnr
end

local split -- the window toggle_split opened

-- Alt+5, through the server socket. 1: opened a second file, 0: closed it, -1: neither.
function M.toggle_split()
  local wins = file_windows()
  for _, win in ipairs(wins) do
    if vim.wo[win].diff then
      vim.notify("Friday: finish the review first", vim.log.levels.WARN)
      return -1
    end
  end
  if #wins == 0 then
    vim.notify("Friday: open a file first", vim.log.levels.WARN)
    return -1
  end
  if #wins > 1 then
    vim.api.nvim_win_close(vim.tbl_contains(wins, split) and split or wins[#wins], false)
    return 0
  end
  vim.api.nvim_set_current_win(wins[1])
  local other = other_file(vim.api.nvim_get_current_buf())
  vim.cmd("rightbelow vsplit")
  split = vim.api.nvim_get_current_win()
  if other then
    vim.api.nvim_win_set_buf(split, other)
  else -- nothing else is open: choose one
    vim.schedule(function()
      Snacks.picker.files()
    end)
  end
  return 1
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
