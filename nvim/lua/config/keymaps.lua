-- Loaded by LazyVim after its own keymaps.
local function cycle(command)
  return function()
    if not vim.wo.diff then -- a review's two sides must stay put
      vim.cmd(command)
    end
  end
end

-- Most terminals send plain Tab for Ctrl+Tab, so normal mode maps both.
for _, key in ipairs({ "<Tab>", "<C-Tab>" }) do
  vim.keymap.set("n", key, cycle("BufferLineCycleNext"), { desc = "Next file tab" })
end
for _, key in ipairs({ "<S-Tab>", "<C-S-Tab>" }) do
  vim.keymap.set("n", key, cycle("BufferLineCyclePrev"), { desc = "Previous file tab" })
end
vim.keymap.set("n", "<M-o>", "<C-i>", { desc = "Jump forward (undoes Ctrl+o)" }) -- Ctrl+i is Tab too
