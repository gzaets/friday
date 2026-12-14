-- Runs after VimEnter (LazyVim's VeryLazy), so no VimEnter autocmds here.
if vim.fn.argc() == 0 then
  Snacks.explorer()
end

require("friday").setup()
