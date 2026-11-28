#!/usr/bin/env bash
# Instalador simples do LightCode para Arch Linux
set -euo pipefail

cd "$(dirname "$0")"

echo "== LightCode: instalador para Arch Linux =="

if [ "${1:-}" = "--desinstalar" ]; then
    if [ -f build/install_manifest.txt ]; then
        echo "Removendo arquivos instalados..."
        sudo xargs -d '\n' -r rm -- < build/install_manifest.txt
        echo "LightCode desinstalado."
    else
        echo "Manifesto de instalação não encontrado. Rode a instalação primeiro."
    fi
    exit 0
fi

if [ -f /etc/os-release ] && ! grep -qi 'arch' /etc/os-release; then
    echo "Aviso: este script foi feito para Arch Linux."
fi

echo "1/4 Instalando dependências..."
sudo pacman -Syu --needed base-devel cmake gtk3 vte3 json-glib lua

echo "2/4 Configurando o build..."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

echo "3/4 Compilando..."
cmake --build build -j"$(nproc)"

echo "4/4 Testando e instalando..."
ctest --test-dir build --output-on-failure
sudo cmake --install build --prefix /usr/local
hash -r

echo ""
echo "Pronto! Execute: lightcode"
echo "Ajuda: lightcode --help"
echo "Para desinstalar: ./instalar.sh --desinstalar"
