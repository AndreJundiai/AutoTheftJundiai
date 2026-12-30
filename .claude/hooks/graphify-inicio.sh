#!/usr/bin/env bash
# Início de sessão: garante o Graphify instalado e o grafo em dia. Só código, sem modelo (sem tokens de API).
# Nunca trava a sessão: se algo falhar, avisa e o Claude trabalha sem o grafo.
VERSAO=0.9.138
export PATH="$HOME/.local/bin:$PATH"
cd "${CLAUDE_PROJECT_DIR:-.}" || exit 0
falha() { echo "AVISO graphify: $1. Não confie em graphify-out/; leia os arquivos."; exit 0; }
if ! command -v graphify >/dev/null 2>&1; then
  if command -v uv >/dev/null 2>&1; then uv tool install "graphifyy==$VERSAO" >/dev/null 2>&1
  elif command -v pipx >/dev/null 2>&1; then pipx install "graphifyy==$VERSAO" >/dev/null 2>&1
  else falha "não instalado e sem uv nem pipx"; fi
  command -v graphify >/dev/null 2>&1 || falha "a instalação falhou"
fi
if [ -f graphify-out/graph.json ]; then graphify update . >/dev/null 2>&1 || falha "a atualização do grafo falhou"
else { graphify extract . --code-only && graphify cluster-only . --no-label; } >/dev/null 2>&1 || falha "a criação do grafo falhou"; fi
echo "graphify: grafo do código em dia ($(git rev-parse --short HEAD 2>/dev/null)). Consulte-o antes de abrir arquivos."
