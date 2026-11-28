# LightCode

Um ambiente de desenvolvimento leve e hackável para Linux, escrito em C com
GTK3, VTE, configuração em JSON, cliente LSP e plugins em Lua. O foco é o Arch
Linux, mas ele compila em qualquer distro com as dependências disponíveis.

O objetivo é ser pequeno e rápido e, ao mesmo tempo, parecer uma IDE completa.

## Instalação rápida no Arch

```bash
git clone https://github.com/alexdavifogaca/Lightcodingtwo.git lightcode
cd lightcode
./instalar.sh
```

O script instala as dependências, compila, roda os testes e instala em
`/usr/local`. Para remover depois:

```bash
./instalar.sh --desinstalar
```

Se preferir fazer na mão:

```bash
sudo pacman -S base-devel cmake gtk3 vte3 json-glib lua
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
sudo cmake --install build --prefix /usr/local
```

Para testar sem instalar: `./build/lightcode` ou `./build/lightcode arquivo.py`.

## Atualização automática

O LightCode consegue se atualizar sozinho a partir do repositório git:

- **Menu → Verificar atualizações…** (ou a paleta de comandos) clona a versão
  mais recente, substitui só os arquivos alterados, remove os que saíram da
  versão nova, recompila e instala.
- No terminal:

```bash
./atualizar.sh              # atualiza, compila e instala
./atualizar.sh --check      # só mostra o que mudaria
./atualizar.sh --sem-build  # atualiza os arquivos sem compilar
lightcode --atualizar       # mesma coisa pelo binário instalado
```

O atualizador preserva `build/`, `.git/` e seus dados de usuário
(`~/.config/lightcode`, plugins e temas). Arquivos modificados localmente no
checkout são sobrescritos. O repositório pode ser trocado em `update_url` no
`config.json` ou no próprio diálogo; marque “Verificar atualizações ao iniciar”
para checar sem abrir o menu.

Servidores de linguagem para o LSP são opcionais: `clangd`, `python-pylsp`,
`typescript-language-server`, `rust-analyzer`, `gopls` etc. (alguns na AUR).

## Recursos

- Editor nativo com lexer próprio (17 linguagens), números de linha, destaque
  da linha atual, indentação automática, fechamento de colchetes e autosave
- Abas, árvore de arquivos, paleta de comandos, abertura rápida, arquivos
  recentes e restauração de sessão
- Busca no arquivo com contador de resultados e F3
- Terminal VTE integrado e painel inferior com abas Terminal, Saída e Problemas
- Executor de linguagens configurável por extensão (Python, JS, Lua, C/C++,
  Rust, Go, Ruby, PHP, Perl, Java, shell…)
- Cliente LSP via stdio: diagnósticos, completar código, informações rápidas e
  ir para definição, com inicialização automática por linguagem
- Navegação estilo Vim opcional: `h/j/k/l`, `i`, `Esc`, `dw`, `dd`, `yy`, `p`,
  `o`, `x` e outros — o restante continua parecido com o VS Code
- Temas embutidos e temas JSON do usuário, com troca instantânea e exportação
- Gerenciador de plugins Lua livre, com criação, ativação e recarga pela interface
- Barra de configurações rápida: tema, fonte, tabulação, linhas, quebra de
  linha, autosave, LSP e Vim, tudo aplicado na hora
- Atualização automática via git: clona a versão nova, substitui só os
  arquivos alterados, remove os obsoletos, recompila e instala
- Configuração escrita pelo próprio app em JSON

## Modo Vim

O modo Vim vem ativado por padrão. Use a barra de configurações ou
**Configurações → Editor** para desativá-lo.

| Comando | Ação |
| --- | --- |
| `h` `j` `k` `l` | esquerda, baixo, cima, direita |
| `w` / `b` | próxima / palavra anterior |
| `0` / `^` / `$` | início / primeiro não-espaço / fim da linha |
| `i` / `a` | entrar no modo inserir antes / depois do cursor |
| `I` / `A` | inserir no início / fim da linha |
| `o` / `O` | abrir linha abaixo / acima e entrar no modo inserir |
| `Esc` | voltar ao modo normal |
| `x` | apagar caractere sob o cursor |
| `dw` / `dd` | apagar palavra / linha |
| `cw` / `cc` | alterar palavra / linha e entrar no modo inserir |
| `yw` / `yy` | copiar palavra / linha |
| `p` / `P` | colar linha depois / antes |
| `d$` / `d0` | apagar até o fim / até o início da linha |

O modo atual aparece na barra de status (`NORMAL`, `INSERIR` ou `EDITAR`).

## Atalhos principais

| Atalho | Ação |
| --- | --- |
| `Ctrl+N` / `Ctrl+O` / `Ctrl+S` | novo / abrir / salvar arquivo |
| `Ctrl+Shift+O` / `Ctrl+Shift+S` | abrir pasta / salvar como |
| `Ctrl+W` / `Ctrl+Tab` | fechar aba / próxima aba |
| `Ctrl+P` / `Ctrl+Shift+P` | abertura rápida / paleta de comandos |
| `Ctrl+F` / `F3` / `Shift+F3` | buscar / próximo / anterior |
| `Ctrl+B` / `Ctrl+J` | barra lateral / painel inferior |
| `Ctrl+Shift+T` | trocar tema |
| `Ctrl+,` | configurações |
| `Ctrl+Shift+L` | gerenciador de plugins |
| `F5` / `Shift+F5` | executar / parar execução |
| ``Ctrl+` `` | terminal |
| `Ctrl+Space` / `Ctrl+Shift+H` / `F12` | completar / informações / definição |
| `Ctrl+Shift+M` | painel de problemas |
| `Ctrl+Alt+U` | verificar atualizações |

## Configuração

Tudo é salvo pelo próprio app:

- Configuração: `~/.config/lightcode/config.json`
- Temas: `~/.config/lightcode/themes/*.json` — veja [docs/THEMES.md](docs/THEMES.md)
- Plugins: `~/.local/share/lightcode/plugins/` — veja [docs/PLUGINS.md](docs/PLUGINS.md)

## Licença

MIT — veja [LICENSE](LICENSE).
