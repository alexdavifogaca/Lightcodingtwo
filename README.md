# LightCode

A lightweight, hackable development environment for Linux, written in C with
GTK3, VTE, JSON configuration, an LSP client and Lua plugins. Primary target is
Arch Linux, but it builds anywhere the dependencies are available.

The goal is to stay small and fast while still feeling like a complete IDE.

## Features

- Native editor with a hand-written syntax lexer (17 languages), line numbers,
  current-line highlight, auto-indent, bracket completion, comment toggle and
  autosave
- Tabs, project file tree, command palette, quick open, recent files and session
  restore
- In-file search with live match count, previous/next and F3 support
- Integrated VTE terminal and a bottom panel with Output and Problems tabs
- Language runner with configurable per-extension shell commands
  (Python, JavaScript, Lua, C/C++, Rust, Go, Ruby, PHP, Perl, Java, shell…)
- LSP client over stdio: diagnostics, completion, hover and go-to-definition,
  with automatic server startup per language
- Built-in themes (Midnight, Nord, Dawn, Ember, Ocean), JSON user themes and a
  theme switcher; the current theme can be exported as JSON
- Free community plugin manager: plugins are Lua scripts with a small API,
  enabled/disabled from the app
- JSON configuration written by the app itself; no hand-editing required
- Quick settings bar: theme, font size, tab width, line numbers, word wrap,
  autosave, current-line highlight and LSP toggle, all applied live

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/lightcode
```

### Dependencies (Arch Linux)

```sh
sudo pacman -S base-devel cmake gtk3 vte3 json-glib lua
```

Optional language servers: `clangd`, `pylsp`, `typescript-language-server`,
`lua-language-server`, `rust-analyzer`, `gopls`.

## Install

```sh
sudo cmake --install build --prefix /usr/local
```

This installs the binary, a `.desktop` file, an icon and the example plugin.

## Usage

```sh
lightcode                 # new session (restores last folder/files)
lightcode file.py         # open one or more files
lightcode --version
lightcode --help
```

### Keyboard shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+N` / `Ctrl+O` / `Ctrl+S` | New / open / save file |
| `Ctrl+Shift+O` / `Ctrl+Shift+S` | Open folder / save as |
| `Ctrl+W` / `Ctrl+Tab` | Close tab / next tab |
| `Ctrl+P` / `Ctrl+Shift+P` | Quick open / command palette |
| `Ctrl+F` / `F3` / `Shift+F3` | Find / next / previous match |
| `Ctrl+G` | Go to line |
| `Ctrl+B` / `Ctrl+J` | Toggle sidebar / bottom panel |
| `Ctrl+Shift+T` | Switch theme |
| `Ctrl+,` | Settings |
| `Ctrl+Shift+L` | Plugin manager |
| `F5` / `Shift+F5` | Run current file / stop run |
| ``Ctrl+` `` | Open terminal |
| `Ctrl+Space` / `Ctrl+Shift+H` / `F12` | LSP completion / hover / definition |
| `Ctrl+Shift+M` | Problems panel |
| `Ctrl+Q` | Quit |

## Configuration

Configuration is written by the app to `~/.config/lightcode/config.json`.

- **Themes:** `~/.config/lightcode/themes/*.json`. Drop a JSON file there and
  run *Reload Themes* from the command palette. *Save Current Theme…* exports
  the active theme as a starting point. See [docs/THEMES.md](docs/THEMES.md).
- **Plugins:** `~/.local/share/lightcode/plugins/<id>/` with a `plugin.json`
  manifest and an `init.lua` script. See [docs/PLUGINS.md](docs/PLUGINS.md).
- **Runners and LSP servers:** editable in *Settings → Tools*. Runner commands
  support `{file}`, `{dir}` and `{name}` placeholders. LSP servers are matched
  by language id and started on demand.

## License

MIT — see [LICENSE](LICENSE).
