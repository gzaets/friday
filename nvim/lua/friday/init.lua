-- friday.nvim: Neovim's side of Friday. Only active when started by `friday`.
local M = {}

function M.setup()
  require("friday.theme").setup() -- palettes work in any Friday Neovim
  local socket = vim.env.FRIDAY_BRIDGE_SOCKET
  if not socket or socket == "" then
    return
  end
  local link = require("friday.link")
  require("friday.tools").register(link)
  require("friday.selection").setup(link)
  require("friday.diff").setup(link)
  require("friday.send").setup(link)
  require("friday.status").setup(link)
  link.start(socket)
end

return M
