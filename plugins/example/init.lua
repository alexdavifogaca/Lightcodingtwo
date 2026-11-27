-- Plugin de exemplo para o LightCode.
-- A tabela global `lightcode` é a API de plugins.

lightcode.register_command("example_hello", "Exemplo: Olá", function()
    local arquivo = lightcode.active_file() or "nenhum arquivo aberto"
    lightcode.status("Olá do Lua! Arquivo ativo: " .. arquivo)
end, "<Ctrl><Alt>h")

lightcode.on("file_open", function(caminho)
    lightcode.status("Plugin viu a abertura: " .. caminho)
end)

lightcode.on("file_save", function(caminho)
    lightcode.status("Plugin viu o salvamento: " .. caminho)
end)
