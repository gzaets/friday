-- Answers to Claude Code's questions about the editor.
local M = {}

local mcp = require("friday.mcp")
local selection = require("friday.selection")

-- Exact name match: vim.fn.bufnr() would treat the path as a pattern.
function M.find_buffer(path)
  local full = vim.fn.fnamemodify(path, ":p")
  for _, buf in ipairs(vim.api.nvim_list_bufs()) do
    if vim.api.nvim_buf_is_loaded(buf) and vim.api.nvim_buf_get_name(buf) == full then
      return buf, full
    end
  end
  return nil, full
end

local function path_from_uri(uri)
  if uri:sub(1, 7) == "file://" then
    return vim.uri_to_fname(uri)
  end
  return uri
end

local severity_names = { "Error", "Warning", "Info", "Hint" }

local function diagnostic_entry(d)
  return {
    message = d.message or "",
    severity = severity_names[d.severity] or "Info",
    range = {
      start = { line = d.lnum or 0, character = d.col or 0 },
      ["end"] = { line = d.end_lnum or d.lnum or 0, character = d.end_col or ((d.col or 0) + 1) },
    },
    source = d.source,
    code = d.code and tostring(d.code) or nil,
  }
end

M.handlers = {}

function M.handlers.getCurrentSelection()
  local current = selection.current() or selection.latest()
  if not current then
    return mcp.json({ success = false, message = "No active editor found" })
  end
  return mcp.json(vim.tbl_extend("force", { success = true }, current))
end

function M.handlers.getLatestSelection()
  local latest = selection.latest()
  if not latest then
    return mcp.json({ success = false, message = "No selection available" })
  end
  return mcp.json(vim.tbl_extend("force", { success = true }, latest))
end

function M.handlers.getOpenEditors()
  local active = vim.api.nvim_get_current_buf()
  local latest = selection.latest()
  local tabs = {}
  for _, buf in ipairs(vim.api.nvim_list_bufs()) do
    if vim.bo[buf].buflisted and selection.is_file_buffer(buf) then
      local path = vim.api.nvim_buf_get_name(buf)
      local is_active = buf == active or (latest ~= nil and latest.filePath == path and not selection.is_file_buffer(active))
      table.insert(tabs, {
        uri = "file://" .. path,
        fileName = path,
        label = vim.fn.fnamemodify(path, ":t"),
        languageId = vim.bo[buf].filetype,
        isActive = is_active,
        isDirty = vim.bo[buf].modified,
        isUntitled = false,
        isPinned = false,
        isPreview = false,
        groupIndex = 0,
        viewColumn = 1,
        isGroupActive = true,
      })
    end
  end
  return mcp.json({ tabs = tabs })
end

function M.handlers.getDiagnostics(params)
  local diagnostics
  if type(params.uri) == "string" then
    local buf, full = M.find_buffer(path_from_uri(params.uri))
    if not buf then
      return mcp.json({ success = false, message = "File must be open to retrieve diagnostics: " .. full })
    end
    diagnostics = vim.diagnostic.get(buf)
  else
    diagnostics = vim.diagnostic.get(nil) -- every buffer
  end
  -- Grouped by file: [{ uri, diagnostics = [...] }, ...]
  local files, by_uri = {}, {}
  for _, d in ipairs(diagnostics) do
    local path = vim.api.nvim_buf_get_name(d.bufnr)
    if path ~= "" then
      local uri = "file://" .. path
      if not by_uri[uri] then
        by_uri[uri] = { uri = uri, diagnostics = {} }
        table.insert(files, by_uri[uri])
      end
      table.insert(by_uri[uri].diagnostics, diagnostic_entry(d))
    end
  end
  return mcp.json(files)
end

function M.handlers.checkDocumentDirty(params)
  local buf, full = M.find_buffer(params.filePath or "")
  if not buf then
    return mcp.json({ success = false, message = "Document not open: " .. full })
  end
  return mcp.json({ success = true, filePath = full, isDirty = vim.bo[buf].modified, isUntitled = false })
end

function M.handlers.saveDocument(params)
  local buf, full = M.find_buffer(params.filePath or "")
  if not buf then
    return mcp.json({ success = false, message = "Document not open: " .. full })
  end
  local ok, err = pcall(vim.api.nvim_buf_call, buf, function()
    vim.cmd("silent write")
  end)
  if not ok then
    return mcp.json({ success = false, filePath = full, saved = false, message = tostring(err) })
  end
  return mcp.json({ success = true, filePath = full, saved = true, message = "Document saved successfully" })
end

function M.register(link)
  for name, handler in pairs(M.handlers) do
    link.on_request(name, handler)
  end
end

return M
