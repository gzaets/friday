-- The color schemes behind Friday's palettes (lua/friday/theme.lua); each loads only when picked.
return {
  { "ellisonleao/gruvbox.nvim", lazy = true, opts = { contrast = "hard" } }, -- #1d2021, like the tmux panes
  { "catppuccin/nvim", name = "catppuccin", lazy = true, opts = { term_colors = true } },
  {
    "projekt0n/github-nvim-theme",
    name = "github-theme",
    lazy = true,
    opts = { palettes = { github_dark_high_contrast = { canvas = { default = "#000000", inset = "#000000" } } } },
  }, -- true black
  { "scottmckendry/cyberdream.nvim", lazy = true },
  {
    "LazyVim/LazyVim",
    opts = {
      colorscheme = function()
        require("friday.theme").load()
      end,
    },
  },
}
