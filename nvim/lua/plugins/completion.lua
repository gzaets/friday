-- Completion only on Ctrl+Space; nothing pops up while you type.
return {
  {
    "saghen/blink.cmp",
    opts = {
      completion = {
        menu = { auto_show = false },
        ghost_text = { enabled = false },
      },
    },
  },
}
