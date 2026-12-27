-- Space c h: header ⇄ source, creating the partner and its definitions (lua/friday/cpp.lua).
return {
  {
    "neovim/nvim-lspconfig",
    opts = function(_, opts)
      local clangd = opts.servers and opts.servers.clangd
      if clangd and clangd.keys then -- LazyVim's plain switch would replace ours once clangd attaches
        clangd.keys = vim.tbl_filter(function(k)
          return k[1] ~= "<leader>ch"
        end, clangd.keys)
      end
    end,
    init = function()
      vim.api.nvim_create_autocmd("FileType", {
        group = vim.api.nvim_create_augroup("friday_cpp", { clear = true }),
        pattern = { "c", "cpp" },
        callback = function(ev)
          vim.keymap.set("n", "<leader>ch", function()
            require("friday.cpp").switch()
          end, { buffer = ev.buf, desc = "Header ⇄ source (creates it, adds definitions)" })
        end,
      })
    end,
  },
}
