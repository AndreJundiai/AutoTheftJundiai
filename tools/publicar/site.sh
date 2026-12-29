#!/usr/bin/env bash
# Monta a pasta do site: o jogo na raiz, as páginas de créditos e privacidade e o caminho antigo (/cpp/).
# Uso: site.sh <pasta do build do navegador> <saída>
set -euo pipefail
RAIZ=$(cd "$(dirname "$0")/../.." && pwd); B=$1; D=$2
mkdir -p "$D/cpp"
cp "$B"/{index.html,coi-sw.js,app.webmanifest,icon-192.png,icon-512.png,atj.js,atj.wasm,atj.data} "$D/"
cp -r "$B/cinema" "$D/"; cp "$RAIZ"/cpp/data/cinema/*.json "$D/cinema/" # o jogo procura aqui o cartaz mais novo e as vozes dos filmes
python3 "$RAIZ/tools/publicar/paginas.py" "$D"
cp -r "$D/cinema" "$D/cpp/" # os aplicativos já instalados procuram os filmes em /cpp/cinema/
cp "$B/coi-sw.js" "$D/cpp/" # quem já visitou tem este arquivo registrado
cat > "$D/cpp/index.html" <<'H'
<!doctype html><html lang="pt-BR"><meta charset="utf-8"><title>Resenha Jundiaí</title>
<script>location.replace('../' + location.search + location.hash)</script><meta http-equiv="refresh" content="1;url=../"><a href="../">Abrir o jogo</a></html>
H
find "$D" -type f -printf '%s %P\n' | sort -rn | head -8
