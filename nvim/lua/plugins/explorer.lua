-- File tree width (LazyVim's default is 40).
return {
  {
    "folke/snacks.nvim",
    opts = {
      picker = {
        sources = {
          explorer = {
            layout = { layout = { width = 30, min_width = 30 } },
          },
        },
      },
    },
  },
}
