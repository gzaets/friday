-- Friday's logo on the start screen.
local art = [[
███████╗   ██████╗    ██╗   ██████╗     █████╗    ██╗   ██╗
██╔════╝   ██╔══██╗   ██║   ██╔══██╗   ██╔══██╗   ╚██╗ ██╔╝
█████╗     ██████╔╝   ██║   ██║  ██║   ███████║    ╚████╔╝
██╔══╝     ██╔══██╗   ██║   ██║  ██║   ██╔══██║     ╚██╔╝
██║     ██╗██║  ██║██╗██║██╗██████╔╝██╗██║  ██║██╗   ██║   ██╗
╚═╝     ╚═╝╚═╝  ╚═╝╚═╝╚═╝╚═╝╚═════╝ ╚═╝╚═╝  ╚═╝╚═╝   ╚═╝   ╚═╝]]

local lines = vim.split(art, "\n")
vim.list_extend(lines, { "", "I D E" })

-- Each line is centered alone: pad all to one width (in columns, not bytes).
local width = 0
for _, line in ipairs(lines) do
  width = math.max(width, vim.fn.strdisplaywidth(line))
end
for i, line in ipairs(lines) do
  local gap = width - vim.fn.strdisplaywidth(line)
  local left = i > 6 and math.floor(gap / 2) or 0 -- the letters stay left-aligned
  lines[i] = string.rep(" ", left) .. line .. string.rep(" ", gap - left)
end

return {
  {
    "folke/snacks.nvim",
    opts = function(_, opts)
      opts.dashboard.preset.header = table.concat(lines, "\n")
      -- stylua: ignore
      opts.dashboard.preset.keys = { -- replaces LazyVim's list
        { icon = " ", key = "f", desc = "Find File", action = ":lua Snacks.dashboard.pick('files')" },
        { icon = " ", key = "n", desc = "New File", action = ":ene | startinsert" },
        { icon = " ", key = "g", desc = "Find Text", action = ":lua Snacks.dashboard.pick('live_grep')" },
        { icon = " ", key = "c", desc = "Config", action = ":lua Snacks.dashboard.pick('files', {cwd = vim.fn.stdpath('config')})" },
      }
      opts.dashboard.sections = { -- the default, minus the plugin load-time line
        { section = "header" },
        { section = "keys", gap = 1, padding = 1 },
      }
    end,
    init = function()
      -- Gruvbox orange; a color scheme load resets it.
      vim.api.nvim_create_autocmd("ColorScheme", {
        group = vim.api.nvim_create_augroup("friday_dashboard", { clear = true }),
        callback = function()
          vim.api.nvim_set_hl(0, "SnacksDashboardHeader", { fg = "#fe8019", bold = true })
        end,
      })
    end,
  },
}
