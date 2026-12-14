-- Tells Claude Code what the Developer is looking at (selection_changed).
-- Lines from 0; `character` is a 0-based byte offset; `end` is exclusive.
local M = {}

local DEBOUNCE_MS = 100

local state = {
  latest = nil, -- last selection in a file buffer
  last_sent = nil, -- JSON, to skip repeats
  timer = nil,
}

-- Not the file tree, terminals, help or the dashboard.
function M.is_file_buffer(buf)
  return vim.api.nvim_buf_is_valid(buf)
    and vim.bo[buf].buftype == ""
    and vim.api.nvim_buf_get_name(buf) ~= ""
end

local function line_text(buf, row)
  return vim.api.nvim_buf_get_lines(buf, row, row + 1, false)[1] or ""
end

-- Byte offset after the character at `col`; é is 2 bytes, 日 is 3.
local function after_char(line, col)
  if col >= #line then
    return #line
  end
  return col + 1 + vim.str_utf_end(line, col + 1)
end

-- nil if the current window isn't showing a file.
function M.current()
  local buf = vim.api.nvim_get_current_buf()
  if not M.is_file_buffer(buf) then
    return nil
  end
  local path = vim.api.nvim_buf_get_name(buf)
  local cursor = vim.api.nvim_win_get_cursor(0) -- { 1-based row, 0-based byte column }
  local mode = vim.fn.mode()

  local start_row, start_col = cursor[1] - 1, cursor[2]
  local end_row, end_col = start_row, start_col
  local text = ""
  local is_empty = true

  if mode == "v" or mode == "V" or mode == "\22" then -- "\22": Ctrl-V block mode
    local anchor = vim.fn.getpos("v") -- { buf, row, col, _ }, 1-based
    start_row, start_col = anchor[2] - 1, anchor[3] - 1
    end_row, end_col = cursor[1] - 1, cursor[2]
    -- Selecting upwards: put them in order.
    if end_row < start_row or (end_row == start_row and end_col < start_col) then
      start_row, start_col, end_row, end_col = end_row, end_col, start_row, start_col
    end
    if mode == "V" then
      start_col = 0
      end_col = #line_text(buf, end_row)
    else
      -- Charwise (and block, as first-to-last): include the last character.
      end_col = after_char(line_text(buf, end_row), end_col)
      start_col = math.min(start_col, #line_text(buf, start_row))
    end
    text = table.concat(vim.api.nvim_buf_get_text(buf, start_row, start_col, end_row, end_col, {}), "\n")
    is_empty = false

    -- Claude Code drops a line ending at character 0. Like VS Code, end on
    -- the next line instead, or at character 1 on the buffer's last line.
    if line_text(buf, end_row) == "" then
      if end_row < vim.api.nvim_buf_line_count(buf) - 1 then
        end_row, end_col = end_row + 1, 0
        text = text .. "\n"
      else
        end_col = 1
      end
    end
  end

  return {
    text = text,
    filePath = path,
    fileUrl = "file://" .. path,
    selection = {
      start = { line = start_row, character = start_col },
      ["end"] = { line = end_row, character = end_col },
      isEmpty = is_empty,
    },
  }
end

function M.latest()
  return state.latest
end

function M.update_now(link)
  local selection = M.current()
  if not selection then
    return -- e.g. in the file tree: keep the last file's selection
  end
  state.latest = selection
  local encoded = vim.json.encode(selection)
  if encoded ~= state.last_sent then
    state.last_sent = encoded
    link.notify("selection_changed", selection)
  end
end

function M.setup(link)
  state.timer = vim.uv.new_timer()
  -- Debounced: wait until the cursor rests.
  local function schedule_update()
    state.timer:stop()
    state.timer:start(DEBOUNCE_MS, 0, vim.schedule_wrap(function()
      M.update_now(link)
    end))
  end
  vim.api.nvim_create_autocmd({ "CursorMoved", "CursorMovedI", "ModeChanged", "BufEnter" }, {
    group = vim.api.nvim_create_augroup("friday_selection", { clear = true }),
    callback = schedule_update,
  })
  link.on_connect(function()
    state.last_sent = nil
    M.update_now(link)
  end)
end

return M
