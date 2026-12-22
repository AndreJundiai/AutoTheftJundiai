#!/usr/bin/env bash
# Versão Linux compatível com sistemas antigos (Debian 11 Bullseye e Ubuntu 20.04: GLIBC 2.31, x86_64).
# Um programa só roda em GLIBC igual ou mais nova que a de onde foi compilado; por isso a compilação é DENTRO de uma imagem com GLIBC 2.31.
# Nada muda na GLIBC de quem joga.
#
#   docker run --rm -v "$PWD:/src" -w /src ubuntu:20.04 bash cpp/linux/compilar.sh cpp/build-linux [opções do cmake...]
#
# Ubuntu 20.04 e Debian 11 têm a mesma GLIBC (2.31) e a mesma libstdc++ (GCC 10). O script também roda em debian:11.
set -euo pipefail
SAIDA="${1:?uso: compilar.sh <pasta de saída> [opções do cmake]}"; shift
RAIZ="$(cd "$(dirname "$0")/../.." && pwd)"
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends ca-certificates git make g++-10 gcc-10 python3-pip binutils libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev \
  libxi-dev libgl-dev libcurl4-openssl-dev zlib1g-dev >/dev/null
python3 -m pip install -q "cmake==3.31.6"   # a destas distribuições é antiga demais para o projeto (3.24+)
export CC=gcc-10 CXX=g++-10
git config --global --add safe.directory '*'
# libstdc++ e libgcc vão dentro do executável: sobra só a GLIBC, X11/OpenGL, libcurl e zlib do sistema
cmake -S "$RAIZ/cpp" -B "$SAIDA" -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc" "$@"
cmake --build "$SAIDA" --target atj -j "${JOBS:-$(nproc)}"
bash "$RAIZ/cpp/linux/conferir-glibc.sh" "$SAIDA/atj" 2.31
