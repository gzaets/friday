-- Friday's palettes: one pick recolors Neovim, tmux (bars, borders, every pane's colors) and Claude.
local M = {}

-- accent: the FRIDAY badge, the active border and Claude's color.
-- muted, subtle and ansi fix what a color scheme gets wrong.
M.themes = {
  { id = "friday", name = "Friday", scheme = "gruvbox", background = "dark", accent = "#fe8019",
    subtle = "#504945", claude = "friday.json" }, -- Claude keeps the hand-tuned theme
  { id = "dark", name = "Dark", scheme = "tokyonight-night", background = "dark", accent = "#7aa2f7",
    muted = "#565f89" },
  { id = "light", name = "Light", scheme = "catppuccin-latte", background = "light", accent = "#8839ef" },
  { id = "contrast", name = "High Contrast Black", scheme = "github_dark_high_contrast", background = "dark",
    accent = "#f7c843", muted = "#9ea7b3", subtle = "#7a828e", ansi = { [0] = "#000000" } },
  { id = "cyberpunk", name = "Cyberpunk", scheme = "cyberdream", background = "dark", accent = "#ff5ef1",
    ansi = { [8] = "#7b8496", [15] = "#ffffff" } }, -- its bright black is nearly the background
  { id = "mocha", name = "Catppuccin Mocha", scheme = "catppuccin-mocha", background = "dark", accent = "#cba6f7" },
  { id = "gruvbox-light", name = "Gruvbox Light", scheme = "gruvbox", background = "light", accent = "#af3a03" },
}

local state_dir = vim.fn.stdpath("state") -- ~/.local/state/friday; bin/friday reads theme.tmux here
local saved_file = state_dir .. "/theme"
local tmux_file = state_dir .. "/theme.tmux"
local claude_file = (vim.env.CLAUDE_CONFIG_DIR or vim.fn.expand("~/.claude")) .. "/themes/friday.json"

local function find(id)
  for _, t in ipairs(M.themes) do
    if t.id == id then
      return t
    end
  end
end

local function read(path)
  local f = io.open(path)
  if not f then
    return nil
  end
  local text = f:read("*a")
  f:close()
  return text
end

-- Only when changed: Claude reloads its theme on every write.
local function write(path, text)
  if read(path) == text then
    return
  end
  vim.fn.mkdir(vim.fs.dirname(path), "p")
  local tmp = path .. ".tmp"
  local f = assert(io.open(tmp, "w"))
  f:write(text)
  f:close()
  vim.uv.fs_rename(tmp, path) -- replaces the file whole, never half-written
end

local function is_hex(c)
  return type(c) == "string" and c:match("^#%x%x%x%x%x%x$") ~= nil
end

-- The color t of the way from a to b.
local function mix(a, b, t)
  local out = "#"
  for i = 2, 6, 2 do
    local x, y = tonumber(a:sub(i, i + 1), 16), tonumber(b:sub(i, i + 1), 16)
    out = out .. string.format("%02x", math.floor(x + (y - x) * t + 0.5))
  end
  return out
end

-- The theme behind the loaded color scheme, if it is one of Friday's.
local function loaded()
  for _, t in ipairs(M.themes) do
    if t.scheme == vim.g.colors_name and t.background == vim.o.background then
      return t
    end
  end
end

local palette

-- The loaded scheme's colors: bg, fg, accent, muted, subtle, ansi[0..15].
function M.palette()
  if palette then
    return palette
  end
  local t = loaded() or {}
  local light = vim.o.background == "light"
  local normal = vim.api.nvim_get_hl(0, { name = "Normal", link = false })
  local bg = normal.bg and string.format("#%06x", normal.bg) or (light and "#ffffff" or "#000000")
  local fg = normal.fg and string.format("#%06x", normal.fg) or (light and "#000000" or "#ffffff")
  local ansi = {}
  for i = 0, 15 do
    local c = (t.ansi and t.ansi[i]) or vim.g["terminal_color_" .. i]
    ansi[i] = is_hex(c) and c:lower() or (i == 0 and bg or fg)
  end
  palette = {
    light = light, bg = bg, fg = fg, ansi = ansi,
    accent = t.accent or ansi[11], muted = t.muted or ansi[8], subtle = t.subtle or mix(bg, fg, 0.2),
  }
  return palette
end

local function tmux_conf(p)
  local lines = {
    "# Written by Neovim (lua/friday/theme.lua) when the palette changes.",
    ("set -g @friday_bg '%s'"):format(p.bg),
    ("set -g @friday_accent '%s'"):format(p.accent),
    ("set -g @friday_muted '%s'"):format(p.muted),
    ("set -g @friday_dim '%s'"):format(p.ansi[7]),
    ("set -g window-style 'bg=%s,fg=%s'"):format(p.bg, p.fg),
    ("set -g window-active-style 'bg=%s,fg=%s'"):format(p.bg, p.fg),
    ("set -g status-style 'bg=%s,fg=%s'"):format(p.bg, p.fg),
    ("set -g pane-border-style 'fg=%s'"):format(p.subtle),
    ("set -g pane-active-border-style 'fg=%s'"):format(p.accent),
  }
  for i = 0, 15 do
    lines[#lines + 1] = ("set -g pane-colours[%d] '%s'"):format(i, p.ansi[i])
  end
  return table.concat(lines, "\n") .. "\n"
end

local function claude_theme(p, name)
  local a = p.ansi
  local function toward(c, t) -- c blended into the background
    return mix(p.bg, c, t)
  end
  return vim.json.encode({
    name = "Friday (" .. name .. ")",
    base = p.light and "light" or "dark",
    overrides = {
      claude = p.accent, claudeShimmer = mix(p.accent, p.fg, 0.4),
      text = p.fg, inverseText = p.bg,
      inactive = p.muted, inactiveShimmer = mix(p.muted, p.fg, 0.3),
      subtle = p.subtle, suggestion = a[12], remember = a[14], ide = a[14],
      permission = a[11], permissionShimmer = mix(a[11], p.fg, 0.4),
      success = a[10], error = a[9], warning = a[11], warningShimmer = mix(a[11], p.fg, 0.4),
      promptBorder = toward(p.fg, 0.35), promptBorderShimmer = toward(p.fg, 0.5),
      planMode = a[12], autoAccept = a[13], bashBorder = a[13],
      diffAdded = toward(a[10], 0.18), diffRemoved = toward(a[9], 0.18),
      diffAddedWord = toward(a[10], 0.35), diffRemovedWord = toward(a[9], 0.35),
      diffAddedDimmed = toward(a[10], 0.08), diffRemovedDimmed = toward(a[9], 0.08),
      userMessageBackground = toward(p.fg, 0.07),
      briefLabelClaude = p.accent, briefLabelYou = a[12],
    },
  }) .. "\n"
end

-- After any color scheme loads: recolor the logo, and inside Friday, tmux and Claude.
local function sync()
  palette = nil
  local p = M.palette()
  vim.api.nvim_set_hl(0, "SnacksDashboardHeader", { fg = p.accent, bold = true })
  local root, tmux = vim.env.FRIDAY_ROOT, vim.env.TMUX
  if not (root and tmux) then
    return
  end
  write(tmux_file, tmux_conf(p))
  vim.system({ "tmux", "-S", vim.split(tmux, ",")[1], "source-file", tmux_file })
  local t = loaded()
  local exact = t and t.claude and read(root .. "/claude/themes/" .. t.claude)
  write(claude_file, exact or claude_theme(p, t and t.name or vim.g.colors_name or "custom"))
end

-- Loads a theme for this Neovim only.
function M.apply(id)
  local t = find(id) or M.themes[1]
  vim.o.background = t.background
  local ok, err = pcall(vim.cmd.colorscheme, t.scheme)
  if not ok then
    vim.notify("Friday: can't load " .. t.scheme .. ": " .. err, vim.log.levels.ERROR)
  end
  M.current = t.id
end

local function saved()
  return vim.trim(read(saved_file) or "")
end

-- Loads a theme and remembers it for every Friday.
function M.set(id)
  if not find(id) then
    vim.notify("Friday: no palette named " .. id, vim.log.levels.WARN)
    return
  end
  M.apply(id)
  write(saved_file, id .. "\n")
end

function M.pick()
  vim.ui.select(M.themes, {
    prompt = "Friday palette",
    format_item = function(t)
      return t.name .. (t.id == M.current and "  (current)" or "")
    end,
  }, function(t)
    if t then
      M.set(t.id)
    end
  end)
end

-- LazyVim's colorscheme hook, at startup.
function M.load()
  local group = vim.api.nvim_create_augroup("friday_theme", { clear = true })
  vim.api.nvim_create_autocmd("ColorScheme", { group = group, callback = sync })
  -- Another Friday changed the palette: follow it when this one is used next.
  vim.api.nvim_create_autocmd("FocusGained", {
    group = group,
    nested = true, -- so loading the scheme still fires ColorScheme, which syncs
    callback = function()
      local id = saved()
      if find(id) and id ~= M.current then
        M.apply(id)
      end
    end,
  })
  M.apply(saved())
end

function M.setup()
  local ids = vim.tbl_map(function(t)
    return t.id
  end, M.themes)
  vim.api.nvim_create_user_command("FridayTheme", function(o)
    if o.args == "" then
      M.pick()
    else
      M.set(o.args)
    end
  end, { nargs = "?", complete = function() return ids end, desc = "Pick Friday's palette" })
  vim.keymap.set("n", "<leader>uP", M.pick, { desc = "Friday palette" })
end

return M
