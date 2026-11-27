# LightCode plugins

Plugins are small Lua scripts stored in
`~/.local/share/lightcode/plugins/<id>/`:

```
my-plugin/
├── plugin.json
└── init.lua
```

## Manifest

```json
{
  "id": "my-plugin",
  "name": "My Plugin",
  "version": "1.0.0",
  "author": "You",
  "description": "What it does",
  "main": "init.lua",
  "enabled": true
}
```

`id` defaults to the folder name and `main` to `init.lua`. The enabled state is
overridden by the app after you toggle it in the Plugin Manager, so `enabled`
in the manifest is only the first-run default.

Use *Plugin Manager* (`Ctrl+Shift+L`) to create, enable, disable and reload
plugins without restarting.

## Lua API

The global `lightcode` table is available inside `init.lua`:

| Function | Description |
| --- | --- |
| `lightcode.version()` | LightCode version string |
| `lightcode.status(text)` | Show a message in the status bar |
| `lightcode.register_command(id, title, fn [, accel])` | Register a command; `fn` takes no arguments |
| `lightcode.on(event, fn)` | Subscribe to `file_open`, `file_save` or `folder_open`; `fn(path)` |
| `lightcode.active_file()` | Absolute path of the active file, or `nil` |
| `lightcode.open_file(path)` | Open a file in a tab |
| `lightcode.selected_text()` | Current selection, or `""` |
| `lightcode.insert(text)` | Insert text at the cursor |
| `lightcode.config(key)` | Read `theme`, `font`, `font_size`, `tab_width`, `autosave`, `word_wrap`, `shell` or `project_root` |

Each plugin has its own Lua state, so globals do not collide between plugins.
Errors are reported in the status bar and do not crash the editor.

## Example

```lua
lightcode.register_command("hello_lua", "Say Hello", function()
    lightcode.status("Hello from Lua! Active file: "
        .. (lightcode.active_file() or "none"))
end, "<Ctrl><Alt>h")

lightcode.on("file_save", function(path)
    lightcode.status("Saved: " .. path)
end)
```

A complete example ships in `plugins/example/`.
