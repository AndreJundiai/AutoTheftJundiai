#!/usr/bin/env bash
# Compila a biblioteca nativa para Android em Release (CMake + Ninja + NDK). Equivalente ao build_android.ps1.
# Uso (na raiz do projeto): bash <skill>/scripts/build_android.sh [fonte=.] — variáveis: ABIS, API, STL
set -euo pipefail
SRC="${1:-.}"
ABIS="${ABIS:-arm64-v8a x86_64}"
API="${API:-24}"
STL="${STL:-c++_static}"
NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_LATEST_HOME:-}}"
if [ -z "$NDK" ] && [ -d "$HOME/Android/Sdk/ndk" ]; then NDK=$(ls -d "$HOME"/Android/Sdk/ndk/* | sort -V | tail -1); fi
[ -f "$NDK/build/cmake/android.toolchain.cmake" ] || { echo "Android NDK não encontrado (defina ANDROID_NDK_HOME)." >&2; exit 1; }
command -v cmake >/dev/null && command -v ninja >/dev/null || { echo "cmake e ninja precisam estar no PATH." >&2; exit 1; }
echo "NDK: $NDK"
for abi in $ABIS; do
  out="build/android/$abi"
  cmake -S "$SRC" -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM="android-$API" -DANDROID_STL="$STL"
  cmake --build "$out"
  find "$out" -name '*.so' -not -path '*/_deps/*' -exec ls -l {} \;
done
