-- Small popups: a short signature while typing; docs on K or Ctrl+k, capped.
return {
  {
    "saghen/blink.cmp",
    event = "LspAttach", -- loaded on first insert, it misses that insert's first `(`
    opts = {
      signature = { -- on `(` and `,`
        enabled = true,
        window = { max_height = 3, show_documentation = false },
      },
      completion = { documentation = { window = { max_height = 12, max_width = 80 } } },
      keymap = { ["<C-k>"] = false }, -- Ctrl+k stays LazyVim's: the full docs
    },
    init = function()
      -- Auto-pairs type `()` by mapping, which blink never sees as a typed `(`.
      vim.api.nvim_create_autocmd("TextChangedI", {
        group = vim.api.nvim_create_augroup("friday_signature", { clear = true }),
        callback = function()
          local col = vim.fn.col(".") - 1
          if
            col > 0
            and vim.api.nvim_get_current_line():sub(col, col) == "("
            and #vim.lsp.get_clients({ bufnr = 0, method = "textDocument/signatureHelp" }) > 0
          then
            require("blink.cmp").show_signature()
          end
        end,
      })
    end,
  },
  {
    "folke/noice.nvim",
    opts = {
      lsp = { signature = { auto_open = { enabled = false } } }, -- blink shows it instead
      views = { hover = { size = { max_height = 12, max_width = 80 } } }, -- K and Ctrl+k
    },
  },
}
