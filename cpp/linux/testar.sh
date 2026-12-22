#!/usr/bin/env bash
# Abre o executável no sistema onde este script roda (ex.: Debian 11) e faz a leitura dos dados do mapa, sem janela.
set -euo pipefail
. /etc/os-release
echo "$PRETTY_NAME · $(ldd --version | head -1)"
if ldd "$1" | grep "not found"; then echo "ERRO: falta biblioteca"; exit 1; fi
"$1" --teste-dados
