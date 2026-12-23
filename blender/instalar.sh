#!/usr/bin/env bash
# Instala o estúdio de personagens do jogo numa pasta só dele, sem sudo e sem mexer no sistema (nem no Python, nem na GLIBC, nem no seu Blender).
#   bash blender/instalar.sh            Blender (módulo oficial bpy), Rigify, MPFB2, ferramentas de glTF
#   bash blender/instalar.sh --janela   também o programa Blender com janela, para editar os .blend à mão
#   bash blender/instalar.sh --testar   só confere o que está instalado
# Pasta: $ATJ_ESTUDIO ou ~/.local/share/atj-estudio. Para desinstalar, apague essa pasta. Rodar de novo continua de onde parou.
set -euo pipefail
DEST=${ATJ_ESTUDIO:-$HOME/.local/share/atj-estudio}
AQUI=$(cd "$(dirname "$0")" && pwd)
# versões fixas: as mesmas com que os modelos do repositório foram gerados
PYTHON=3.13
BPY=5.3.1
UV=0.14.0
UV_SHA=db600d1278ae358b79cad74f956e1e147a9d234303dbf67c2749bb9f0446bb66
UV_URL=https://files.pythonhosted.org/packages/82/2e/71128f4d8235d7d82560f0c9ab305f26880a2122e4402f464dff7aae14f1/uv-0.14.0-py3-none-manylinux2014_x86_64.manylinux_2_17_x86_64.whl
MPFB_COMMIT=30c159e4632ce72a6c0c6ec9650987cf432608cc
VALIDADOR=2.0.0-dev.3.10
passo() { printf '\n== %s\n' "$1"; }
erro() { echo "ERRO: $1" >&2; exit 1; }

testar() {
  passo 'Conferindo'
  ATJ_ESTUDIO=$DEST "$AQUI/estudio.sh" python "$AQUI/scripts/testar_estudio.py"
}
janela=0
for a in "$@"; do
  case $a in
    --janela) janela=1 ;;
    --testar) testar; exit ;;
    *) sed -n '2,6p' "$0"; exit 1 ;;
  esac
done

[ "$(uname -s)-$(uname -m)" = Linux-x86_64 ] || erro 'este instalador é para Linux x86_64. No Windows e no Mac: pip install bpy (docs/blender.md)'
glibc=$(ldd --version | head -1 | grep -oE '[0-9]+\.[0-9]+$')
[ "$(printf '2.28\n%s\n' "$glibc" | sort -V | head -1)" = 2.28 ] || erro "GLIBC $glibc é antiga demais para o Blender (precisa de 2.28; o Debian 11 tem 2.31)"
for p in git python3; do command -v $p >/dev/null || erro "falta $p: sudo apt install $p"; done
mkdir -p "$DEST/bin"

passo "uv $UV (baixa o Python $PYTHON; o do Debian 11 é o 3.9)"
if ! "$DEST/bin/uv" --version 2>/dev/null | grep -q " $UV"; then
  python3 - "$UV_URL" "$UV_SHA" "$DEST/bin/uv" <<'PY'
import hashlib, io, os, sys, urllib.request, zipfile
url, sha, destino = sys.argv[1:]
d = urllib.request.urlopen(url, timeout=120).read()
if hashlib.sha256(d).hexdigest() != sha:
    sys.exit('ERRO: o arquivo do uv não confere com o SHA-256 esperado')
z = zipfile.ZipFile(io.BytesIO(d))
with open(destino, 'wb') as f:
    f.write(z.read(next(n for n in z.namelist() if n.endswith('/scripts/uv'))))
os.chmod(destino, 0o755)
PY
fi
"$DEST/bin/uv" --version

passo "Python $PYTHON e Blender $BPY (módulo bpy, com Rigify, FBX, glTF e BVH)"
export UV_PYTHON_INSTALL_DIR=$DEST/python UV_CACHE_DIR=$DEST/cache
[ -x "$DEST/py/bin/python" ] || "$DEST/bin/uv" venv --quiet --managed-python --python "$PYTHON" "$DEST/py"
"$DEST/bin/uv" pip install --quiet --python "$DEST/py/bin/python" -r "$AQUI/requisitos.txt"

# bibliotecas da área de trabalho que o Blender liga mesmo sem janela; quase todo computador com tela já tem
so=$(ls "$DEST"/py/lib/python*/site-packages/bpy/__init__*.so)
faltam=$(ldd "$so" | awk '/not found/{print $1}' | sort -u)
if [ -n "$faltam" ]; then
  pacotes=$(for l in $faltam; do case $l in
    libXfixes.so.3) echo libxfixes3 ;; libXi.so.6) echo libxi6 ;; libXxf86vm.so.1) echo libxxf86vm1 ;; libXrender.so.1) echo libxrender1 ;;
    libX11.so.6) echo libx11-6 ;; libXext.so.6) echo libxext6 ;; libxkbcommon.so.0) echo libxkbcommon0 ;; libSM.so.6) echo libsm6 ;; libICE.so.6) echo libice6 ;;
    libGL.so.1) echo libgl1 ;; libEGL.so.1) echo libegl1 ;; libgomp.so.1) echo libgomp1 ;; *) echo "($l)" ;;
  esac; done | sort -u | tr '\n' ' ')
  erro "faltam bibliotecas do sistema. Rode e tente de novo: sudo apt install $pacotes"
fi

passo 'MPFB2 (MakeHuman para o Blender)'
if [ "$(git -C "$DEST/mpfb2" rev-parse HEAD 2>/dev/null || true)" != "$MPFB_COMMIT" ]; then
  mkdir -p "$DEST/mpfb2"
  git -C "$DEST/mpfb2" init --quiet
  git -C "$DEST/mpfb2" fetch --quiet --depth 1 https://github.com/makehumancommunity/mpfb2 "$MPFB_COMMIT"
  git -C "$DEST/mpfb2" -c advice.detachedHead=false checkout --quiet --force FETCH_HEAD
fi
echo "commit $MPFB_COMMIT"

passo 'Validador oficial de glTF (Khronos)'
if command -v npm >/dev/null; then
  npm install --silent --no-audit --no-fund --prefix "$DEST/node" "gltf-validator@$VALIDADOR"
else
  echo 'sem npm: pulei (só serve para conferir; os .glb saem igual)'
fi

if [ $janela = 1 ]; then
  passo "Programa Blender $BPY com janela"
  nome=blender-$BPY-linux-x64
  if [ ! -x "$DEST/$nome/blender" ]; then
    base=https://download.blender.org/release/Blender${BPY%.*}
    python3 - "$base" "$nome.tar.xz" "blender-$BPY.sha256" "$DEST" <<'PY'
import hashlib, os, sys, tarfile, urllib.request
base, arq, somas, dest = sys.argv[1:]
abre = lambda n: urllib.request.urlopen(f'{base}/{n}', timeout=120)
esperado = next(l.split()[0] for l in abre(somas).read().decode().splitlines() if l.split()[-1].lstrip('*') == arq)
tmp, h = os.path.join(dest, arq), hashlib.sha256()
with abre(arq) as r, open(tmp, 'wb') as f:
    while b := r.read(1 << 20):
        f.write(b)
        h.update(b)
if h.hexdigest() != esperado:
    os.remove(tmp)
    sys.exit('ERRO: o Blender baixado não confere com o SHA-256 publicado')
with tarfile.open(tmp) as t:
    t.extractall(dest)
os.remove(tmp)
PY
  fi
  echo "abrir: bash blender/estudio.sh janela arquivo.blend"
fi
testar
rm -rf "$DEST/cache"
echo; echo "Pronto, em $DEST. Comece por: bash blender/estudio.sh ajuda"
