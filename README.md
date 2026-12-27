# Friday

A terminal editor for pair programming with Claude Code, styled after F.R.I.D.A.Y., Tony Stark's second AI assistant.

```
┌──────────────────────────────┬───────────────┐
│ Tree │ Editor (Neovim)       │ Friday        │
│      │                       │ (Claude Code) │
├──────┴───────────────────────┴───────────────┤
│ Terminal                                     │
└──────────────────────────────────────────────┘
```

## Install

Needs Linux, tmux ≥ 3.2, Neovim ≥ 0.11, git, CMake ≥ 3.28, a C++20 compiler (gcc 13 / clang 18), Ninja, Python 3, a [Nerd Font](https://www.nerdfonts.com/) in your terminal, and [Claude Code](https://docs.claude.com/en/docs/claude-code).

```sh
sudo apt install ninja-build htop
cmake --preset release && cmake --build --preset release   # again after each update
```

## Use

```sh
bin/friday [project-dir]     # open or reattach (default: current folder)
bin/friday -i [project-dir]  # editor only, no Claude
bin/friday -d [project-dir]  # start without attaching
bin/friday -k [project-dir]  # shut down
bin/friday -l [project-dir]  # show the Bridge's log
bin/friday --list            # list running sessions
```

Friday uses its own tmux server and Neovim config (`~/.config/friday`, linked to `nvim/` on first run). Your own tmux and `~/.config/nvim` are untouched. Claude's theme is `~/.claude/themes/friday.json`, rewritten when you change palette.

| Key | |
|---|---|
| `Alt+h/j/k/l` | move between panes |
| `Alt+1` / `2` / `3` / `4` | hide or bring back the file tree / editor / Claude / terminal (hidden panes keep running) |
| `Alt+5` | swap Claude for a second file, side by side; again to swap back (`Ctrl+h/l` moves between the two) |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | next / previous open file, in normal mode (so are `Tab` / `Shift+Tab`) |
| `Alt+o` | jump forward after `Ctrl+o` (`Ctrl+i` is the same key as Tab in a terminal) |
| `Alt+=` | bring every pane back at default sizes |
| `Alt+Shift+h/j/k/l` | resize the current pane (or drag a border with the mouse) |
| `Ctrl-b d` | detach; `friday` brings it back |
| `Ctrl-b q` | shut down |
| `Space a s` | send the selection or current line to Claude |
| `Space a f` | send the whole file |
| `Space a a` | jump to Claude's pane |
| `:w` / `Space a d` | accept / reject a proposed edit |
| `Ctrl+Space` | show completions (nothing pops up on its own) |
| `K` / `Ctrl+k` | docs for the name under the cursor / the call you're typing |
| `Space c h` | C/C++: switch header ⇄ source; creates the missing one and adds stubs for what the header declares |
| `Space u P` | pick a color palette: Friday, Dark, Light, High Contrast Black, Cyberpunk, Catppuccin Mocha, Gruvbox Light |

Panes keep their proportions when the window resizes; windows under 120 columns start with just the editor. Change the sizes in [tmux/friday.tmux.conf](tmux/friday.tmux.conf).

A palette recolors the editor, tmux bars, borders, every pane's colors and Claude at once, and every Friday remembers it. Add your own in [nvim/lua/friday/theme.lua](nvim/lua/friday/theme.lua).

Reviews need Claude in its default "manual" permission mode (`Shift+Tab` in Claude's pane cycles modes). Friday's personality is in [persona/friday.md](persona/friday.md).

## License

Copyright (C) 2026 gzaets. [GPL-3.0-or-later](LICENSE): you may use, change and share Friday, but shared changes must stay GPL with their source available.
