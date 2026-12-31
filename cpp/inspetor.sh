#!/bin/bash
# INSPETOR: três robôs percorrem Jundiaí com os comandos do jogador (dirigem, andam, correm, pulam) e outros observam as missões; junta tudo num relatório.
# uso: cpp/inspetor.sh [cidade|missoes|tudo] [pasta de saída]     (precisa de cpp/build/atj compilado; ~5 min cada parte)
set -u; aqui="$(cd "$(dirname "$0")" && pwd)"; oque="${1:-tudo}"; sai="${2:-$aqui/build/inspetor}"; mkdir -p "$sai"; cd "$aqui/build" || exit 1
export ATJ_CACHE="${ATJ_CACHE:-$aqui/build/cache-mapa}" ATJ_SEM_DESENHO=1 ATJ_TELA="${ATJ_TELA:-960x540}" ATJ_QUALIDADE="${ATJ_QUALIDADE:-1}"
if [ "$oque" != missoes ]; then
  for k in 0 1 2; do mkdir -p "$sai/cidade$k"; ATJ_INSPETOR=$k/3 timeout 900 xvfb-run -a ./atj --teste-mapa 9000 "$sai/cidade$k" > "$sai/cidade$k.log" 2>&1 & done; wait
fi
if [ "$oque" != cidade ]; then
  export sai; printf '%s\n' 1,4 5,8 9,12 13,16 17,19 20,22 23,25 26,28 29,31 32,34 35,36 37,38 39,41 42,44 45,47 48,50 |
    xargs -P 3 -I{} bash -c 'mkdir -p "$sai/missoes{}"; env -u ATJ_SEM_DESENHO ATJ_INSPETOR=0/1 ATJ_MISSOES_DE={} ATJ_LEVE=1 ATJ_SOMBRA=0 ATJ_TELA=640x360 ATJ_DESENHA_CADA=8 timeout 600 xvfb-run -a ./atj --teste-missoes 3000 "$sai/missoes{}" > "$sai/missoes{}.log" 2>&1'
fi
cd "$sai" && {
  echo "== percurso"; grep -ahE '^INSPETOR\|' ./*.log
  echo "== velocidade do transito"; grep -ahE '^VELOCIDADE\|' cidade*.log 2>/dev/null
  echo "== achados por tipo (lugares, segundos)"; grep -ah '^TOTAL|' ./*.log | awk -F'|' '{a[$2]+=$3; b[$2]+=$4} END {for (k in a) printf "%-34s %4d %8.1f\n", k, a[k], b[k]}' | sort -k2 -nr
  echo "== missoes que nao terminaram"; grep -L APROVADO missoes*.log 2>/dev/null
  echo "== cada achado: tipo|x|z|parada|rua|detalhe|foto"; grep -ah '^ACHADO|' ./*.log | cut -d'|' -f2- | sort -u
  echo; echo "== O QUE PRECISA MELHORAR (tirado desta rodada, do mais visto para o menos)"
  grep -ah '^TOTAL|' ./*.log | awk -F'|' '{a[$2]+=$3} END {for (k in a) if (a[k] > 0) printf "%d|%s\n", a[k], k}' | sort -t'|' -k1 -nr | while IFS='|' read -r n k; do
    printf -- '- %s: %d lugar(es), por exemplo %s\n' "$(tr _ ' ' <<< "$k")" "$n" "$(grep -ah "^ACHADO|$k|" ./*.log | head -1 | awk -F'|' '{print $6 " (" $5 ")"}')"; done
  echo; echo "== PENDENCIAS E O QUE PRECISA ACRESCENTAR (lista mantida em logs/INSPETOR.md: atualizar a cada rodada)"; cat "$aqui/../logs/INSPETOR.md"
} | tee "$sai/relatorio.txt"
