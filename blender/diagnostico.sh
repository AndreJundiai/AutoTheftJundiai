#!/usr/bin/env bash
# Mostra o que este computador tem e o que falta para criar personagens e jogar. Só lê: não instala nem muda nada.
#   bash blender/diagnostico.sh [> diagnostico.txt]
# O relatório não traz nome de usuário, nome da máquina, endereço de rede nem número de série.
set -u
falta=0
tem() { command -v "$1" >/dev/null 2>&1; }
linha() { printf '%-22s %s\n' "$1" "$2"; }
nota() { printf '  -> %s\n' "$1"; }
# maior_igual A B: verdadeiro se a versão A for igual ou maior que B
maior_igual() { [ "$(printf '%s\n%s\n' "$2" "$1" | sort -V | head -1)" = "$2" ]; }

echo '== Sistema'
( . /etc/os-release 2>/dev/null; linha 'Sistema' "${PRETTY_NAME:-desconhecido}" )
linha 'Núcleo e arquitetura' "$(uname -r) $(uname -m)"
glibc=$(ldd --version 2>/dev/null | head -1 | grep -oE '[0-9]+\.[0-9]+$')
linha 'GLIBC' "${glibc:-não achei}"
maior_igual "${glibc:-0}" 2.28 || { nota 'o Blender pede GLIBC 2.28; atualize a distribuição (não troque a GLIBC à mão)'; falta=1; }
maior_igual "${glibc:-0}" 2.30 || { nota 'o jogo em C++ para Linux pede GLIBC 2.30'; falta=1; }
[ "$(uname -m)" = x86_64 ] || { nota 'o Blender para Linux só existe pronto para x86_64'; falta=1; }

echo; echo '== Processador e memória'
linha 'Processador' "$(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | sed 's/^ *//')"
linha 'Núcleos' "$(nproc)"
grep -qw sse4_2 /proc/cpuinfo || { nota 'o Blender pede processador com SSE4.2'; falta=1; }
mem=$(awk '/MemTotal/{printf "%d", $2/1024}' /proc/meminfo)
linha 'Memória' "$mem MB (livre: $(awk '/MemAvailable/{printf "%d", $2/1024}' /proc/meminfo) MB)"
[ "$mem" -ge 7000 ] || nota 'com menos de 8 GB, gere uma pessoa por vez e feche o navegador'
aqui=$(cd "$(dirname "$0")" && pwd)
livre=$(df -Pm "$aqui" | awk 'NR==2{print $4}')
linha 'Disco livre' "$livre MB"
[ "$livre" -ge 3000 ] || { nota 'a instalação precisa de cerca de 2 GB durante o download'; falta=1; }

echo; echo '== Placa de vídeo'
achou=0
for d in /sys/class/drm/card[0-9]*/device; do
  [ -e "$d/vendor" ] || continue
  achou=1
  linha 'Placa' "$(cat "$d/vendor"):$(cat "$d/device") driver $(basename "$(readlink "$d/driver" 2>/dev/null)" 2>/dev/null)"
done
[ $achou = 1 ] || linha 'Placa' 'nenhuma encontrada'
tem lspci && lspci 2>/dev/null | grep -iE 'vga|3d|display' | sed 's/^[^ ]* /  /'
if tem glxinfo && [ -n "${DISPLAY:-}" ]; then
  gl=$(glxinfo -B 2>/dev/null)
  linha 'OpenGL' "$(echo "$gl" | sed -n 's/^OpenGL renderer string: //p')"
  versao=$(echo "$gl" | sed -n 's/^OpenGL core profile version string: \([0-9.]*\).*/\1/p')
  linha 'Versão do OpenGL' "${versao:-?}"
  maior_igual "${versao:-0}" 4.3 || nota 'a janela do Blender 5 pede OpenGL 4.3; por comando (sem janela) ele funciona assim mesmo'
  echo "$gl" | grep -qi llvmpipe && nota 'a placa não está sendo usada (llvmpipe = desenho pelo processador): instale o driver dela'
else
  linha 'OpenGL' 'não medi (sudo apt install mesa-utils, e rode dentro da área de trabalho)'
fi
tem nvidia-smi && linha 'NVIDIA' "$(nvidia-smi --query-gpu=name,driver_version,memory.total --format=csv,noheader 2>/dev/null)"

echo; echo '== Programas'
for p in git curl python3 node npm cmake g++ docker assimp; do
  if tem $p; then linha "$p" "$($p --version 2>&1 | grep -m1 .)"; else linha "$p" 'não instalado'; fi
done
tem blender && linha 'blender do sistema' "$(blender --version 2>/dev/null | head -1)"
dest=${ATJ_ESTUDIO:-$HOME/.local/share/atj-estudio}
if [ -x "$dest/py/bin/python" ]; then linha 'Estúdio do projeto' 'instalado'; else linha 'Estúdio do projeto' 'falta: rode blender/instalar.sh'; fi
echo
[ $falta = 0 ] && echo 'Resultado: este computador serve.' || echo 'Resultado: há impedimentos; veja as linhas com "->".'
exit $falta
