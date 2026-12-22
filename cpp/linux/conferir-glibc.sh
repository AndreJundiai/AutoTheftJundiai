#!/usr/bin/env bash
# Reprova (código 1) se o executável pedir GLIBC mais nova que o limite: conferir-glibc.sh <executável> [2.31]
set -euo pipefail
LIMITE="${2:-2.31}"
MAIOR="$(objdump -T "$1" | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -Vu | tail -1)"
echo "$1: precisa da GLIBC $MAIOR (limite $LIMITE)"
[ -n "$MAIOR" ] && [ "$(printf '%s\n%s\n' "$MAIOR" "$LIMITE" | sort -V | tail -1)" = "$LIMITE" ]
