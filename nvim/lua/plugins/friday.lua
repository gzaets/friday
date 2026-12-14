-- Friday's status in lualine (lua/friday/status.lua).
return {
  {
    "nvim-lualine/lualine.nvim",
    opts = function(_, opts)
      table.insert(opts.sections.lualine_x, 1, {
        function()
          return require("friday.status").text()
        end,
        cond = function()
          return require("friday.status").active()
        end,
        color = function()
          return require("friday.status").color()
        end,
      })
    end,
  },
}
