# LightCode themes

Themes are JSON files in `~/.config/lightcode/themes/`. Any `.json` file there
is loaded at startup; run *Reload Themes* from the command palette to pick up
new files without restarting. The active theme id is stored in `config.json`.

The easiest way to start is *Save Current Theme…*, which writes a complete JSON
copy of the active theme. Every field is optional: missing values fall back to
Midnight.

```json
{
  "id": "my-theme",
  "name": "My Theme",
  "dark": true,
  "bg": "#0d1017",
  "fg": "#c8d3e0",
  "muted": "#7b8798",
  "panel": "#131822",
  "border": "#1e2532",
  "accent": "#6cb6ff",
  "accent2": "#a78bfa",
  "selection": "#1e3a5f",
  "cursor": "#6cb6ff",
  "line": "#151b26",
  "gutter": "#0d1017",
  "gutter_fg": "#485568",
  "comment": "#5b6a80",
  "keyword": "#c792ea",
  "string": "#9ece6a",
  "number": "#ff9e64",
  "function": "#7aa2f7",
  "type": "#2ac3de",
  "constant": "#ff9e64",
  "variable": "#c8d3e0",
  "operator": "#89ddff",
  "tag": "#f7768e",
  "error": "#f7768e",
  "warning": "#e0af68",
  "success": "#9ece6a",
  "info": "#7dcfff"
}
```

Colors are used for the GTK CSS, the editor gutter, syntax highlighting,
diagnostics, the terminal and the output panel. Use *Switch Theme…*
(`Ctrl+Shift+T`) to preview the installed themes instantly.
