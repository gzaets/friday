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

Claude Code sees what you're looking at in Neovim: the current file, your selection, diagnostics and open files. When it wants to change a file, the proposal opens as a side-by-side diff: edit it if you like, then `:w` to accept or `Space a d` to reject.

## Install

Needs Linux, tmux ≥ 3.2, Neovim ≥ 0.11, git, CMake ≥ 3.28, a C++20 compiler (gcc 13 / clang 18), Ninja, Python 3, a [Nerd Font](https://www.nerdfonts.com/) in your terminal, and [Claude Code](https://docs.claude.com/en/docs/claude-code). htop is optional.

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

Friday uses its own tmux server and Neovim config (`~/.config/friday`, linked to `nvim/` on first run); your own tmux and `~/.config/nvim` are untouched. It also links a theme into `~/.claude/themes/`.

| Key | |
|---|---|
| `Alt+h/j/k/l` | move between panes |
| `Ctrl-b d` | detach; `friday` brings it back |
| `Ctrl-b q` | shut down |
| `Space a s` | send the selection or current line to Claude |
| `Space a f` | send the whole file |
| `Space a a` | jump to Claude's pane |
| `:w` / `Space a d` | accept / reject a proposed edit |
| `Ctrl+Space` | show completions (nothing pops up on its own) |

Reviews need Claude in its default "manual" permission mode (`Shift+Tab` in Claude's pane cycles modes). Quitting Neovim starts a fresh one; the bottom pane runs htop until you press `q`. Friday's personality is in [persona/friday.md](persona/friday.md).

## License

MIT
