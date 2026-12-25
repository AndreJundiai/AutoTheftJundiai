#!/usr/bin/env bash
# Folha de comparação gráfica: 8 câmeras fixas (4 ruas e horas, rosto, carro, noite, calçada) numa imagem só.
#   tools/texturas/comparar.sh SAIDA.jpg [qualidade 0-3] [pasta do atj]     (~2,5 min num servidor de 4 núcleos, sem placa de vídeo)
# Rode antes e depois da mudança; a mesma câmera cai sempre no mesmo lugar da folha.
set -euo pipefail
RAIZ=$(cd "$(dirname "$0")/../.." && pwd); SAIDA=$(realpath -m "$1"); Q=${2:-2}; BIN=$(realpath "${3:-$RAIZ/cpp/build}"); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
tira() { # nome hora olho
  mkdir -p "$T/$1"
  (cd "$BIN" && ATJ_CACHE="$RAIZ/cpp/build/cache-mapa" ATJ_HORA=$2 ATJ_OLHO=$3 ATJ_TELA=960x540 ATJ_QUALIDADE=$Q ATJ_MOVIMENTO=1 ATJ_FOTO_EM=2 LIBGL_ALWAYS_SOFTWARE=1 \
    timeout 112 xvfb-run -a ./atj --teste-mapa 2.3 "$T/$1" > "$T/$1/log" 2>&1) || true
  if grep -E "SHADER:.*(rror|ailed)" "$T/$1/log"; then echo "ATENÇÃO: erro de shader na câmera $1"; fi
}
tira 1 15 131,69,1.7,67,-2 & tira 2 17.3 131,69,1.7,-113,-1 & tira 3 10 131,69,1.7,-20,0 & tira 4 12 131,69,6,150,-8 & wait
tira 5 11 gente2.6 & tira 6 14 carro0 & tira 7 21 131,69,1.7,67,-2 & tira 8 21 131,69,1.7,-113,-1 & wait
"${PYTHON:-python3}" - "$T" "$SAIDA" <<'P'
import glob, sys
from PIL import Image
t, saida = sys.argv[1:]; W = Image.new("RGB", (1920, 2160)); faltam = []
for i in range(8):
    g = sorted(glob.glob(f"{t}/{i + 1}/tela*.png"))
    if g: W.paste(Image.open(g[-1]).convert("RGB").resize((960, 540)), (i % 2 * 960, i // 2 * 540))
    else: faltam.append(i + 1)
W.save(saida, quality=88); print(saida, "| câmeras sem foto:", faltam or "nenhuma")
P
