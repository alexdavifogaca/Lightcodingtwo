# LightCode

A lightweight, hackable development environment for Linux, written in C with
GTK3, VTE, JSON configuration and Lua plugins. Designed for Arch Linux, but it
builds anywhere the dependencies are available.

## Features

- Fast native editor with syntax highlighting and line numbers
- Tabs, file tree, command palette, quick open, in-file search
- Integrated terminal (VTE) and language runner (Python, JS, C, Rust, Lua…)
- LSP client with diagnostics, completion, hover and go-to-definition
- Free community plugin manager with a Lua API
- JSON themes and JSON configuration
- Autosave, session restore and a keyboard-first workflow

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

## Configuration

Configuration lives in `~/.config/lightcode/config.json` and is written by the
app. Themes are JSON files in `~/.config/lightcode/themes/`. Plugins live in
`~/.local/share/lightcode/plugins/`.

## License

MIT
