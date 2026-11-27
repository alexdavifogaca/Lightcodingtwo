-- Example LightCode plugin.
-- The global `lightcode` table is the plugin API.

lightcode.register_command("example_hello", "Example: Hello", function()
    local file = lightcode.active_file() or "no file open"
    lightcode.status("Hello from Lua! Active file: " .. file)
end, "<Ctrl><Alt>h")

lightcode.on("file_open", function(path)
    lightcode.status("Plugin saw open: " .. path)
end)

lightcode.on("file_save", function(path)
    lightcode.status("Plugin saw save: " .. path)
end)
