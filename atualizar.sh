#!/usr/bin/env bash
# LightCode - atualizador automático.
#
# Clona a versão mais recente do repositório, substitui somente os arquivos
# que mudaram, remove os arquivos que não existem mais na versão nova e,
# opcionalmente, recompila e instala o app.
#
# Uso:
#   ./atualizar.sh                 atualiza, compila e instala
#   ./atualizar.sh --check         apenas mostra o que mudaria
#   ./atualizar.sh --sem-build     atualiza os arquivos sem compilar
#   ./atualizar.sh --sem-instalar  compila mas não instala
#   ./atualizar.sh --dir DIR       atualiza outro checkout
#   ./atualizar.sh --url URL       usa outro repositório remoto
#
# O diretório de destino precisa ser um checkout do LightCode. Arquivos
# modificados localmente são sobrescritos.
set -u

# Este script pode substituir a si mesmo durante a atualização. Para o bash
# não ler um arquivo que está sendo reescrito, ele é reexecutado a partir de
# uma cópia em memória antes de qualquer alteração.
if [ "${LC_UPDATE_REEXEC:-0}" != "1" ]; then
    LC_UPDATE_REEXEC=1 exec bash -c "$(cat -- "$0")" "$0" "$@"
fi

MODE=update
DIR=""
URL=""
DO_BUILD=1
DO_INSTALL=1
JOBS="$(nproc 2>/dev/null || echo 2)"

while [ $# -gt 0 ]; do
    case "$1" in
        --check)        MODE=check ;;
        --dir)          shift; DIR="${1:-}" ;;
        --url)          shift; URL="${1:-}" ;;
        --sem-build)    DO_BUILD=0 ;;
        --build)        DO_BUILD=1 ;;
        --instalar)     DO_INSTALL=1 ;;
        --sem-instalar) DO_INSTALL=0 ;;
        --jobs)         shift; JOBS="${1:-}" ;;
        -h|--help)
            sed -n '2,17p' "$0"
            exit 0
            ;;
        *)
            echo "Opção desconhecida: $1" >&2
            exit 2
            ;;
    esac
    shift
done

if [ -z "$DIR" ]; then
    DIR="$(cd -- "$(dirname -- "$0")" >/dev/null 2>&1 && pwd)"
fi

if [ -z "$DIR" ] || [ "$DIR" = "/" ] || [ ! -f "$DIR/CMakeLists.txt" ]; then
    echo "ERRO: '$DIR' não parece ser o código-fonte do LightCode (CMakeLists.txt ausente)."
    echo "Clone o repositório e rode o atualizador de dentro dele."
    exit 2
fi
DIR="$(cd "$DIR" && pwd)"

if [ -z "$URL" ] && git -C "$DIR" rev-parse --git-dir >/dev/null 2>&1; then
    URL="$(git -C "$DIR" remote get-url origin 2>/dev/null || true)"
fi
if [ -z "$URL" ]; then
    URL="https://github.com/alexdavifogaca/Lightcodingtwo.git"
fi

if ! command -v git >/dev/null 2>&1; then
    echo "ERRO: git não encontrado. Instale com: sudo pacman -S git"
    exit 2
fi

TMP="$(mktemp -d "${TMPDIR:-/tmp}/lightcode-update.XXXXXX")" || {
    echo "ERRO: não foi possível criar diretório temporário."
    exit 2
}
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT
trap 'cleanup; exit 130' INT
trap 'cleanup; exit 143' TERM

echo "LightCode · atualizador"
echo "Repositório: $URL"
echo "Destino:     $DIR"
if [ "$MODE" = check ]; then
    echo "Modo:        verificação (nada será alterado)"
fi
echo

echo "→ Clonando a versão mais recente…"
if ! git clone --depth 1 --quiet "$URL" "$TMP/repo"; then
    echo "ERRO: não foi possível clonar $URL"
    exit 3
fi

NEWDIR="$TMP/repo"
NEWREV="$(git -C "$NEWDIR" rev-parse --short HEAD 2>/dev/null || echo '?')"
NEWVER="$(sed -n 's/^project(lightcode VERSION \([0-9][0-9.]*\).*/\1/p' \
    "$NEWDIR/CMakeLists.txt" 2>/dev/null | head -n1)"
[ -n "$NEWVER" ] || NEWVER="desconhecida"
echo "  commit $NEWREV · versão $NEWVER"
echo

git -C "$NEWDIR" ls-files > "$TMP/new.list" || {
    echo "ERRO: falha ao listar os arquivos da versão nova."
    exit 3
}
if git -C "$DIR" rev-parse --git-dir >/dev/null 2>&1; then
    git -C "$DIR" ls-files > "$TMP/old.list" || : > "$TMP/old.list"
else
    : > "$TMP/old.list"
    echo "AVISO: $DIR não é um repositório git; arquivos obsoletos não serão removidos."
    echo
fi

added=0
changed=0
same=0
removed=0

while IFS= read -r f; do
    [ -n "$f" ] || continue
    case "$f" in
        .git/*|build/*) continue ;;
    esac
    newf="$NEWDIR/$f"
    oldf="$DIR/$f"
    if [ -f "$oldf" ] && cmp -s -- "$newf" "$oldf"; then
        same=$((same + 1))
        continue
    fi
    if [ -e "$oldf" ]; then
        changed=$((changed + 1))
        tag="alterado"
    else
        added=$((added + 1))
        tag="novo"
    fi
    if [ "$MODE" = update ]; then
        mkdir -p -- "$DIR/$(dirname -- "$f")" || {
            echo "ERRO: falha ao criar diretório para $f"
            exit 4
        }
        tmpf="$oldf.lc-update.$$"
        if ! cp -a -- "$newf" "$tmpf"; then
            echo "ERRO: falha ao copiar $f"
            rm -f -- "$tmpf"
            exit 4
        fi
        if ! mv -f -- "$tmpf" "$oldf"; then
            echo "ERRO: falha ao substituir $f"
            rm -f -- "$tmpf"
            exit 4
        fi
        echo "  + $f ($tag)"
    else
        echo "  $f ($tag)"
    fi
done < "$TMP/new.list"

while IFS= read -r f; do
    [ -n "$f" ] || continue
    case "$f" in
        .git/*|build/*) continue ;;
    esac
    if grep -Fxq -- "$f" "$TMP/new.list"; then
        continue
    fi
    [ -e "$DIR/$f" ] || continue
    removed=$((removed + 1))
    if [ "$MODE" = update ]; then
        rm -f -- "$DIR/$f" || {
            echo "ERRO: falha ao remover $f"
            exit 5
        }
        echo "  - $f (removido)"
        d="$(dirname -- "$f")"
        while [ "$d" != "." ] && [ "$d" != "/" ]; do
            rmdir -- "$DIR/$d" 2>/dev/null || break
            d="$(dirname -- "$d")"
        done
    else
        echo "  $f (seria removido)"
    fi
done < "$TMP/old.list"

echo
echo "Resumo: $added novo(s), $changed alterado(s), $removed removido(s), $same sem mudança."

if [ "$MODE" = check ]; then
    if [ $((added + changed + removed)) -eq 0 ]; then
        echo "STATUS: up-to-date"
    else
        echo "STATUS: updates-available"
    fi
    exit 0
fi

if [ "$DO_BUILD" = 1 ]; then
    echo
    echo "→ Configurando o build…"
    if ! cmake -S "$DIR" -B "$DIR/build" -DCMAKE_BUILD_TYPE=Release; then
        echo "ERRO: configuração do cmake falhou."
        exit 6
    fi
    echo "→ Compilando com $JOBS job(s)…"
    if ! cmake --build "$DIR/build" -j"$JOBS"; then
        echo "ERRO: compilação falhou."
        exit 7
    fi
    echo "  binário: $DIR/build/lightcode"

    if [ "$DO_INSTALL" = 1 ]; then
        echo "→ Instalando em /usr/local…"
        if [ "$(id -u)" = "0" ] || [ -w /usr/local ]; then
            if ! cmake --install "$DIR/build" --prefix /usr/local; then
                echo "ERRO: instalação falhou."
                exit 8
            fi
        elif command -v pkexec >/dev/null 2>&1; then
            if ! pkexec cmake --install "$DIR/build" --prefix /usr/local; then
                echo "ERRO: instalação cancelada ou falhou."
                exit 8
            fi
        else
            echo "AVISO: sem permissão em /usr/local e sem pkexec."
            echo "Instale manualmente: sudo cmake --install \"$DIR/build\" --prefix /usr/local"
        fi
    fi
fi

echo
echo "STATUS: updated"
