-- Review: Claude's proposed edit opens in a diff tab and waits.
-- :w accepts (with your edits); <leader>ad or :q rejects.
local M = {}

local mcp = require("friday.mcp")
local find_buffer = require("friday.tools").find_buffer

-- Open proposals by tab_name: { name, client, target, reply, status,
-- tab, current, proposal, augroup, view_closed }
local diffs = {}

local function short(path)
  return vim.fn.fnamemodify(path, ":~:.")
end

-- The bytes :w would write: 'fileformat' line breaks and 'eol'.
local function buffer_text(buf)
  local bo = vim.bo[buf]
  local line_break = ({ dos = "\r\n", mac = "\r" })[bo.fileformat] or "\n"
  local text = table.concat(vim.api.nvim_buf_get_lines(buf, 0, -1, false), line_break)
  local bytes = vim.api.nvim_buf_call(buf, function()
    return vim.fn.wordcount().bytes
  end)
  if bytes > 0 and (bo.eol or bo.fixeol) then
    text = text .. line_break
  end
  return text
end

-- The inverse of buffer_text.
local function set_buffer_text(buf, text)
  local bo = vim.bo[buf]
  bo.fileformat = "unix"
  if text:find("\r\n", 1, true) then
    bo.fileformat = "dos"
    text = text:gsub("\r\n", "\n")
  end
  local ends_with_newline = text:sub(-1) == "\n"
  if ends_with_newline then
    text = text:sub(1, -2)
  end
  bo.eol = ends_with_newline
  bo.fixeol = ends_with_newline
  local lines = vim.split(text, "\n", { plain = true })
  bo.undolevels = -1 -- so `u` can't empty the buffer
  vim.api.nvim_buf_set_lines(buf, 0, -1, false, lines)
  bo.undolevels = -123456 -- back to the global value
  bo.modified = false
end

local function read_file(path)
  local file = io.open(path, "rb")
  if not file then
    return nil
  end
  local text = file:read("*a")
  file:close()
  return text
end

local function make_buffer(label, text, filetype, editable)
  local buf = vim.api.nvim_create_buf(false, true)
  local name = "friday://" .. label
  local n = 1
  while not pcall(vim.api.nvim_buf_set_name, buf, name .. (n > 1 and (" #" .. n) or "")) do
    n = n + 1 -- names must be unique
  end
  vim.bo[buf].buftype = editable and "acwrite" or "nofile" -- acwrite: :w runs BufWriteCmd
  set_buffer_text(buf, text)
  vim.bo[buf].modifiable = editable
  if filetype then
    vim.bo[buf].filetype = filetype
  end
  return buf
end

-- Picks up the file Claude just wrote.
local function reload(path)
  local buf = find_buffer(path)
  if buf then
    pcall(vim.cmd.checktime, buf)
  end
end

local function close_view(d)
  if d.view_closed then
    return
  end
  d.view_closed = true
  pcall(vim.api.nvim_del_augroup_by_id, d.augroup) -- first, so closing isn't a reject
  if vim.api.nvim_tabpage_is_valid(d.tab) then
    if #vim.api.nvim_list_tabpages() == 1 then
      vim.cmd("tabnew") -- the last tab can't close
    end
    pcall(vim.cmd, "tabclose " .. vim.api.nvim_tabpage_get_number(d.tab))
  end
  for _, buf in ipairs({ d.current, d.proposal }) do
    if vim.api.nvim_buf_is_valid(buf) then
      pcall(vim.api.nvim_buf_delete, buf, { force = true })
    end
  end
end

function M.pending_count()
  local n = 0
  for _, d in pairs(diffs) do
    if d.status == "pending" then
      n = n + 1
    end
  end
  return n
end

local function refresh_status()
  require("friday.status").refresh()
end

-- Answers Claude if it still waits, then closes the view.
local function finish(d, status)
  if d.status == "pending" then
    d.status = status
    if status == "accepted" then
      d.reply(mcp.text("FILE_SAVED", buffer_text(d.proposal)))
    elseif status == "rejected" then
      d.reply(mcp.text("DIFF_REJECTED", d.name))
    end
  end
  close_view(d)
  -- Accepted diffs stay until close_tab, which reloads the file.
  if d.status ~= "accepted" and diffs[d.name] == d then
    diffs[d.name] = nil
  end
  refresh_status()
end

local function accept(d)
  vim.bo[d.proposal].modified = false
  if d.status ~= "pending" then
    return
  end
  finish(d, "accepted")
  vim.notify("Friday: accepted. Claude is saving " .. short(d.target))
end

local function reject(d)
  if d.status == "pending" then
    vim.notify("Friday: rejected the proposed edit to " .. short(d.target))
  end
  finish(d, "rejected")
end

local function current_diff()
  local tab = vim.api.nvim_get_current_tabpage()
  for _, d in pairs(diffs) do
    if d.tab == tab and not d.view_closed then
      return d
    end
  end
end

function M.reject_current()
  local d = current_diff()
  if d then
    reject(d)
  else
    vim.notify("Friday: no proposed edit in this tab", vim.log.levels.WARN)
  end
end

-- openDiff: calls reply() once the Developer decides.
function M.open(params, reply)
  for _, key in ipairs({ "old_file_path", "new_file_path", "new_file_contents", "tab_name" }) do
    if type(params[key]) ~= "string" then
      reply(mcp.error("openDiff: missing " .. key))
      return
    end
  end
  if diffs[params.tab_name] then -- a reused tab_name replaces the old proposal
    reject(diffs[params.tab_name])
  end

  local target = vim.fn.fnamemodify(params.new_file_path, ":p")
  local old_text = read_file(vim.fn.fnamemodify(params.old_file_path, ":p"))
  local filetype = vim.filetype.match({ filename = target })
  local d = {
    name = params.tab_name,
    client = params.client,
    target = target,
    reply = reply,
    status = "pending",
  }
  d.current = make_buffer(short(target) .. (old_text and " (current)" or " (new file)"), old_text or "", filetype, false)
  d.proposal = make_buffer(short(target) .. " (proposed)", params.new_file_contents, filetype, true)
  diffs[d.name] = d

  vim.cmd("tab sbuffer " .. d.current)
  d.tab = vim.api.nvim_get_current_tabpage()
  local current_win = vim.api.nvim_get_current_win()
  vim.cmd("rightbelow vertical sbuffer " .. d.proposal)
  local proposal_win = vim.api.nvim_get_current_win()
  for _, win in ipairs({ current_win, proposal_win }) do
    vim.api.nvim_win_call(win, function()
      vim.cmd("diffthis")
    end)
  end
  vim.wo[current_win].winbar = old_text and " Current file" or " New file"
  vim.wo[proposal_win].winbar = " Friday's proposal   :w accept · <leader>ad reject"
  vim.api.nvim_win_set_cursor(proposal_win, { 1, 0 })
  if vim.fn.diff_hlID(1, 1) == 0 then
    pcall(vim.cmd, "normal! ]c") -- to the first change
  end

  d.augroup = vim.api.nvim_create_augroup("friday_diff_" .. d.proposal, { clear = true })
  vim.api.nvim_create_autocmd("BufWriteCmd", {
    group = d.augroup,
    buffer = d.proposal,
    callback = function()
      vim.bo[d.proposal].modified = false
      -- Later: :wq's quit must still find the diff's window.
      vim.schedule(function()
        accept(d)
      end)
    end,
  })
  for _, win in ipairs({ current_win, proposal_win }) do
    vim.api.nvim_create_autocmd("WinClosed", {
      group = d.augroup,
      pattern = tostring(win),
      callback = function()
        vim.schedule(function()
          reject(d) -- no-op if :wq just accepted
        end)
      end,
    })
  end

  local message = "Friday: proposed edit to " .. short(target)
  local open_buf = find_buffer(target)
  if open_buf and vim.bo[open_buf].modified then
    message = message .. "\n(your unsaved changes to it are not in the comparison)"
  end
  vim.notify(message)
  refresh_status()
  require("friday.layout").run("reveal", "editor") -- if hidden, or the review goes unseen
end

-- close_tab: Claude is done with a diff. It doesn't read the answer.
function M.close_tab(params)
  local d = diffs[params.tab_name or ""]
  if d then
    finish(d, "rejected") -- only if still pending
    diffs[d.name] = nil
    reload(d.target)
    vim.defer_fn(function()
      reload(d.target) -- in case Claude's write lands late
    end, 500)
  end
  return mcp.text("TAB_CLOSED")
end

-- Closes `client`'s diffs (all if nil), rejecting pending ones so the
-- Bridge forgets them. Returns how many were open.
local function close_all(client)
  local closed = 0
  for _, d in pairs(diffs) do
    if client == nil or d.client == client then
      if not d.view_closed then
        closed = closed + 1
      end
      finish(d, "rejected")
      diffs[d.name] = nil
    end
  end
  return closed
end

function M.close_all_diff_tabs(params)
  return mcp.text("CLOSED_" .. close_all(params.client) .. "_DIFF_TABS")
end

function M.setup(link)
  link.on_request_async("openDiff", M.open)
  link.on_request("close_tab", M.close_tab)
  link.on_request("closeAllDiffTabs", M.close_all_diff_tabs)
  link.on_notify("client_disconnected", function(params)
    if close_all(params.client) > 0 then
      vim.notify("Friday: Claude disconnected; closed its proposed edits")
    end
  end)
  link.on_disconnect(function()
    if close_all(nil) > 0 then
      vim.notify("Friday: lost the Bridge; closed the proposed edits", vim.log.levels.WARN)
    end
  end)
  vim.api.nvim_create_user_command("FridayReject", M.reject_current, { desc = "Reject Friday's proposed edit" })
  vim.keymap.set("n", "<leader>ad", M.reject_current, { desc = "Reject Friday's proposed edit" })
end

return M
