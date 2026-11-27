# Plugins do LightCode

Os plugins são pequenos scripts Lua guardados em
`~/.local/share/lightcode/plugins/<id>/`:

```
meu-plugin/
├── plugin.json
└── init.lua
```

## Manifesto

```json
{
  "id": "meu-plugin",
  "name": "Meu plugin",
  "version": "1.0.0",
  "author": "Você",
  "description": "O que ele faz",
  "main": "init.lua",
  "enabled": true
}
```

`id` usa o nome da pasta se omitido e `main` usa `init.lua`. O estado de
ativação é sobrescrito pelo app depois que você alterna no Gerenciador de
plugins, então `enabled` no manifesto é apenas o padrão da primeira execução.

Use **Gerenciador de plugins** (`Ctrl+Shift+L`) para criar, ativar, desativar e
recarregar plugins sem reiniciar.

## API Lua

A tabela global `lightcode` está disponível dentro de `init.lua`:

| Função | Descrição |
| --- | --- |
| `lightcode.version()` | versão do LightCode |
| `lightcode.status(texto)` | mostra uma mensagem na barra de status |
| `lightcode.register_command(id, título, fn [, atalho])` | registra um comando sem argumentos |
| `lightcode.on(evento, fn)` | assina `file_open`, `file_save` ou `folder_open`; `fn(caminho)` |
| `lightcode.active_file()` | caminho absoluto do arquivo ativo, ou `nil` |
| `lightcode.open_file(caminho)` | abre um arquivo em uma aba |
| `lightcode.selected_text()` | seleção atual, ou `""` |
| `lightcode.insert(texto)` | insere texto no cursor |
| `lightcode.config(chave)` | lê `theme`, `font`, `font_size`, `tab_width`, `autosave`, `word_wrap`, `shell` ou `project_root` |

Cada plugin tem seu próprio estado Lua, então variáveis globais não colidem.
Erros aparecem na barra de status e não derrubam o editor.

## Exemplo

```lua
lightcode.register_command("ola_lua", "Dizer olá", function()
    lightcode.status("Olá do Lua! Arquivo ativo: "
        .. (lightcode.active_file() or "nenhum"))
end, "<Ctrl><Alt>h")

lightcode.on("file_save", function(caminho)
    lightcode.status("Salvo: " .. caminho)
end)
```

Um exemplo completo vem em `plugins/example/`.
