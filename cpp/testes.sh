#!/bin/bash
# TESTES DO JOGO EM NÍVEIS (Linux; sem monitor usa o xvfb). Compila antes; para no primeiro nível que falhar.
#   ./testes.sh rapido     o que foi alterado desde o último commit   (meta: 10 s)   a cada mudança
#   ./testes.sh medio      pessoas, trânsito, polícia, colisão, briga (meta: 1 min)  ao fechar um grupo de correções
#   ./testes.sh completo   10 min de jogo com 1, 20 e 50 pessoas + desempenho com gráficos (meta: 3 min)  uma vez, no final
#   ./testes.sh tudo       a bateria inteira, sem parar nas falhas    antes de publicar (o GitHub também roda)
#   ./testes.sh falhas     só os que falharam na última vez
#   ./testes.sh <expressão> os testes com esse nome (ex.: policia)
# Um teste sem avançar por 30 s é encerrado e diz onde parou (src/tools/TempoTeste.hpp). No fim sai o tempo de cada um.
cd "$(dirname "$0")/build" || { echo "compile primeiro: ver cpp/README.md"; exit 1; }
{ cmake . && cmake --build . --target atj -j "$(nproc)"; } > compilar.log 2>&1 || { grep -A3 -E "error|erro" compilar.log | head -20; echo "NAO COMPILOU"; exit 1; }
nivel=${1:-rapido}; para=--stop-on-failure
case $nivel in
rapido)
  r='dados_|fofoca_logica|npcs-rapido'; m=$(cd .. && { git diff --name-only HEAD -- .; git ls-files -o --exclude-standard .; })
  grep -qE "physics/|Vehicle|TesteFisica" <<<"$m" && r+='|fisica_'
  grep -qE "Multidao|Elenco|models/" <<<"$m" && r+='|animacao_2'
  grep -qE "viagem|cidades" <<<"$m" && r+='|viagem_receitas'
  grep -qE "Policia" <<<"$m" && r+='|npcs-perseguicao'
  grep -qE "ai/Traffic|RoadGraph" <<<"$m" && r+='|bairro_movimento' ;;
medio) r='bairro_(npcs-(multidao|tiroteio|perseguicao|travado)|movimento|atropelo|briga|policia|batidas|tombos|objetos|pedreira|roca|jogada|preso|sobreposto|relogio|hud)$' ;;
completo) r='npcs-longo|roteiro_mapa_real' ;;
tudo) r='.'; para= ;;
falhas) r='.'; para=--rerun-failed ;;
*) r=$nivel; para= ;;
esac
tela=(); [ -z "$DISPLAY" ] && tela=(xvfb-run -a)
# sem placa de vídeo cada teste ocupa de 2,5 a 4,6 GB: quatro pesados juntos estouram a memória e o sistema mata um deles ("Subprocess killed"). Só abre quantos cabem
juntos=$(awk -v n="$(nproc)" '/MemAvailable/ { j = int($2 / 4600000); print j < 1 ? 1 : j > n ? n : j }' /proc/meminfo); juntos=${juntos:-2}
LIBGL_ALWAYS_SOFTWARE=1 "${tela[@]}" ctest -j "$juntos" $para --no-tests=error -R "$r" > testes.log 2>&1; s=$?
grep -E "Test +#" testes.log | sed -E 's/.*#[0-9]+: ([^ ]+) .*(Passed|Failed|Timeout|Not Run|Exception)[^0-9]* ([0-9.]+) sec.*/\3 s  \1  \2/; s/Passed/ok/; s/Failed/FALHOU/' | sort -rn
grep -aE "FALHOU|FALHA|RUIM|TRAVOU|SEM LUGAR|NAO CHEGOU" Testing/Temporary/LastTest.log | cut -c1-200
grep -E "tests passed|Total Test" testes.log
exit $s
