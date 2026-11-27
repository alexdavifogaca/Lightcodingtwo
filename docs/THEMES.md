# Temas do LightCode

Temas são arquivos JSON em `~/.config/lightcode/themes/`. Qualquer `.json`
ali é carregado na inicialização; use **Recarregar temas** na paleta de comandos
para pegar arquivos novos sem reiniciar. O id do tema ativo fica em
`config.json`.

A forma mais fácil de começar é **Salvar tema atual…**, que escreve uma cópia
JSON completa do tema ativo. Todos os campos são opcionais; valores ausentes
usam o Meia-noite como base.

```json
{
  "id": "meu-tema",
  "name": "Meu tema",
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

As cores valem para o CSS do GTK, gutter, syntax highlight, diagnósticos,
terminal e painel de saída. Use **Trocar tema…** (`Ctrl+Shift+T`) para ver os
temas instalados na hora.
