-- MCP tool results, the shape Claude Code's IDE tools answer with.
local M = {}

-- One text item per argument.
function M.text(...)
  local content = {}
  for _, text in ipairs({ ... }) do
    table.insert(content, { type = "text", text = text })
  end
  return { content = content }
end

-- One text item holding `value` as JSON.
function M.json(value)
  return M.text(vim.json.encode(value))
end

function M.error(text)
  local result = M.text(text)
  result.isError = true
  return result
end

return M
