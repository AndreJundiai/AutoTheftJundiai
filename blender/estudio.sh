#!/usr/bin/env bash
# Porta de entrada do estúdio de personagens (instale antes com blender/instalar.sh). Uso: bash blender/estudio.sh COMANDO [opções]
#   personagem ...   cria, muda e refaz pessoas do jogo          (scripts/criar_personagem.py)
#   rig ...          põe esqueleto num corpo parado              (scripts/auto_rig.py)
#   animacao ...     traz uma animação de BVH, FBX, GLB ou .blend (scripts/importar_animacao.py)
#   livres ...       captura de movimento livre da CMU           (scripts/animacoes_livres.py)
#   mixamo ...       arquivos baixados do Mixamo, se você usar   (scripts/import_mixamo.py)
#   foto ...         foto de estúdio de um .glb                  (tools/blender/foto.py)
#   validar          confere todos os modelos do jogo
#   testar           prova o estúdio inteiro
#   janela [arq]     abre o Blender com janela (instalar.sh --janela)
#   python ...       o Python do estúdio
# Cada comando explica as opções com --help. Guia: docs/personagens.md
set -euo pipefail
AQUI=$(cd "$(dirname "$0")" && pwd)
DEST=${ATJ_ESTUDIO:-$HOME/.local/share/atj-estudio}
ajuda() { sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; }
cmd=${1:-ajuda}
[ $# -gt 0 ] && shift
case $cmd in ajuda|-h|--help) ajuda; exit ;; esac
[ -x "$DEST/py/bin/python" ] || { echo 'ERRO: o estúdio não está instalado. Rode: bash blender/instalar.sh' >&2; exit 1; }
export MPFB_DADOS=${MPFB_DADOS:-$DEST/mpfb2/src/mpfb/data} BLENDER_USER_RESOURCES=${BLENDER_USER_RESOURCES:-$DEST/usuario} ATJ_ESTUDIO=$DEST
mkdir -p "$BLENDER_USER_RESOURCES"
PY=$DEST/py/bin/python
case $cmd in
  personagem) exec "$PY" "$AQUI/scripts/criar_personagem.py" "$@" ;;
  rig) exec "$PY" "$AQUI/scripts/auto_rig.py" "$@" ;;
  animacao) exec "$PY" "$AQUI/scripts/importar_animacao.py" "$@" ;;
  livres) exec "$PY" "$AQUI/scripts/animacoes_livres.py" "$@" ;;
  mixamo) exec "$PY" "$AQUI/scripts/import_mixamo.py" "$@" ;;
  foto) exec "$PY" "$AQUI/../tools/blender/foto.py" "$@" ;;
  validar) exec "$PY" "$AQUI/scripts/validate_assets.py" "$@" ;;
  testar) "$PY" "$AQUI/scripts/testar_estudio.py" && "$PY" "$AQUI/scripts/testar_mixamo.py" && exec "$PY" "$AQUI/scripts/testar_auto_rig.py" ;;
  python) exec "$PY" "$@" ;;
  janela) b=$(ls -d "$DEST"/blender-*-linux-x64/blender 2>/dev/null | tail -1); [ -n "$b" ] || { echo 'ERRO: rode bash blender/instalar.sh --janela' >&2; exit 1; }; 
    arq=(); if [ $# -gt 0 ] && [[ $1 != -* ]]; then arq=("$1"); shift; fi  # primeiro liga as extensões, depois abre o arquivo
    exec "$b" --python "$AQUI/scripts/_janela.py" "${arq[@]}" "$@" ;;
  *) echo "ERRO: comando desconhecido: $cmd" >&2; ajuda; exit 1 ;;
esac
