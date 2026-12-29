#!/bin/bash
# Mede uma versão do jogo C++ do mesmo jeito a cada etapa: ms por quadro e memória no PC, e o tamanho do download no navegador.
#   tools/perf/medir_etapa.sh <pasta do executável> [pasta do build-web] [qualidades, ex.: "0 1 2"]
# O passeio é sempre o mesmo (carro a 20 m/s, semente 5, 12 h). Sem placa de vídeo (LLVMpipe) o valor só serve para comparar versões.
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); exe=$(cd "$1" && pwd); web=${2:-}; quais=${3:-"0 1 2"}
export ATJ_CACHE=${ATJ_CACHE:-$R/cpp/build/cache-mapa} ATJ_PASSEIO=20 ATJ_SEMENTE=5 ATJ_HORA=12 ATJ_TELA=${ATJ_TELA:-960x540} LIBGL_ALWAYS_SOFTWARE=1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
for q in $quais; do
  (cd "$exe" && ATJ_QUALIDADE=$q timeout 170 xvfb-run -a sh -c './atj --teste-mapa '"${SEG:-6}"' '"$T"' & p=$!; m=0; while kill -0 $p 2>/dev/null; do r=$(awk "/VmHWM/{print \$2}" /proc/$p/status 2>/dev/null); [ -n "$r" ] && m=$r; sleep 0.3; done; echo "PICO_KB $m"' > "$T/log$q" 2>&1)
  ms=$(grep -a '^perfil' "$T/log$q" | cut -d'|' -f1 | awk '{s=0; for(i=1;i<=NF;i++) if($i ~ /^[0-9.]+$/) s+=$i; printf "%.1f", s}')
  mb=$(awk '/^PICO_KB/{printf "%.0f", $2/1024}' "$T/log$q")
  echo "qualidade $q: ${ms:-?} ms por quadro ($(awk -v m="${ms:-0}" 'BEGIN{if (m>0) printf "%.1f", 1000/m; else printf "?"}') FPS) · pico de memória ${mb:-?} MB"
done
if [ -n "$web" ]; then
  soma=0
  for f in atj.data atj.wasm atj.js index.html; do
    b=$(stat -c %s "$web/$f"); g=$(gzip -9c "$web/$f" | wc -c); soma=$((soma+g)); awk -v f="$f" -v b="$b" -v g="$g" 'BEGIN{printf "%-11s %8.2f MB · com gzip %6.2f MB\n", f, b/1048576, g/1048576}'
  done
  awk -v s=$soma 'BEGIN{printf "download total (com gzip): %.2f MB\n", s/1048576}'
fi
