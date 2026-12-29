#!/usr/bin/env python3
"""
Monta cpp/data/textos/licencas.txt (a tela "Licenças de terceiros" do jogo e do site) com os avisos tirados do código-fonte
das bibliotecas que o CMake baixou, para nenhum texto de licença ser digitado à mão.

  python3 tools/publicar/licencas.py cpp/build/_deps

Mudou de biblioteca ou de versão? Rode de novo e confira o que mudou no git.
"""
import os, re, sys
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
D = sys.argv[1]; EXT = os.path.join(D, 'raylib-src/src/external')
le = lambda *p: open(os.path.join(*p), encoding='utf-8', errors='replace').read()

MIT = '''Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.'''


def limpo(t):
    """Junta as linhas de cada parágrafo (a tela quebra na largura dela) e tira o que a fonte do jogo não desenha."""
    t = re.sub(r'^[ \t]*(\*+/?|//+|/\*+|=+$|-{5,}$|#+)[ \t]?', '', t.replace('\r', ''), flags=re.M).replace('\ufeff', '').replace('\t', ' ')
    ps = [re.sub(r'\s*\n\s*', ' ', p).strip() for p in re.split(r'\n\s*\n', t)]
    ps = [q for p in ps for q in re.split(r' (?=[23]\. (?:Altered|This))', p)] # itens da lista, um por parágrafo
    return '\n\n'.join(re.sub(r'  +', ' ', p) for p in ps if p)


def aviso(arq):
    """As linhas de copyright de um arquivo da raylib, sem repetir."""
    vistos = []
    for l in re.findall(r'^.*Copyright (?:\(c\)|©).*$', le(EXT, arq), flags=re.M | re.I):
        l = limpo(l).strip(' *#/')
        if l not in vistos and len(l) < 200: vistos.append(l)
    return vistos


MITS = [
    ('Jolt Physics 5.2 (física)', 'https://github.com/jrouwe/JoltPhysics', 'joltphysics-src/LICENSE'),
    ('Lua 5.4 (roteiro das missões)', 'https://www.lua.org', 'lua-src/lua.h'),
    ('JSON for Modern C++ 3.11 (leitura de dados)', 'https://github.com/nlohmann/json', 'json-src/LICENSE.MIT'),
    ('meshoptimizer 0.22 (modelos)', 'https://github.com/zeux/meshoptimizer', 'meshoptimizer-src/LICENSE.md'),
    ('Effekseer (fogo, fumaça e explosões)', 'https://effekseer.github.io', 'effekseer-src/LICENSE'),
    ('FastNoise Lite 1.1 (terreno e vegetação)', 'https://github.com/Auburn/FastNoiseLite', 'fastnoiselite-src/LICENSE'),
]
s = ['# Licenças de terceiros', 'O jogo usa os programas, a letra e os dados abaixo. Os avisos originais ficam em inglês.', '']
s += ['## raylib 6.2 (janela, desenho e som)', '> https://www.raylib.com', limpo(le(D, 'raylib-src/LICENSE')), '']
s += ['## GLFW (janela no computador)', '> https://www.glfw.org', limpo(le(EXT, 'glfw/LICENSE.md')), '']
s += ['## Recast & Detour 1.6 (caminhos das pessoas)', '> https://github.com/recastnavigation/recastnavigation', limpo(le(D, 'recastnavigation-src/License.txt')), '']
s += ['## Bibliotecas com licença MIT', 'O texto da licença MIT, logo depois da lista, vale para cada uma delas.', '']
for nome, url, arq in MITS:
    cs = re.findall(r'^[* ]*(Copyright ?(?:\([cC]\)|©|\d{4}).*)$', le(D, arq), flags=re.M)
    if not cs: sys.exit(f'sem aviso de direitos em {arq}')
    s += [nome, '; '.join(re.sub(r' \([^)]*@[^)]*\)', '', limpo(c)) for c in cs), '> ' + url, '']
s += ['Componentes que vêm com a raylib:']
for arq in ('cgltf.h', 'jar_xm.h', 'qoa.h', 'qoi.h', 'm3d.h', 'par_shapes.h', 'sdefl.h', 'sinfl.h', 'stb_image.h', 'stb_image_resize2.h', 'stb_image_write.h', 'stb_rect_pack.h', 'stb_truetype.h', 'stb_vorbis.c', 'tinyobj_loader_c.h', 'vox_loader.h', 'glad.h'):
    c = aviso(arq)
    if c: s.append(f'- {arq}: ' + '; '.join(c))
s += ['', 'Licença MIT', MIT, '']
s += ['## Componentes em domínio público', 'dr_wav, dr_mp3 e miniaudio, de David Reid, à escolha de quem usa: domínio público ou MIT-0. jar_mod, de Joshua Reisenauer, e jar_xm (libxm, de Romain Dalmaso): domínio público ou WTFPL 2.', '']
s += ['## Emscripten e musl (versão do navegador)', '> https://emscripten.org', 'Copyright (c) 2010-2014 Emscripten authors, see AUTHORS file. Copyright © 2005-2020 Rich Felker, et al. (musl). Licença MIT, com o texto acima.', '']
s += ['## zlib (dados comprimidos)', '> https://zlib.net', limpo(le(AQUI := os.path.dirname(os.path.abspath(__file__)), 'avisos/zlib.txt')), '']
s += ['## curl (internet no computador)', '> https://curl.se', limpo(le(AQUI, 'avisos/curl.txt')), '']
s += ['## Letra Inter', '> https://rsms.me/inter/', limpo(le(RAIZ, 'cpp/data/fonts/OFL.txt')), '']
s += ['## Vozes', 'As falas foram gravadas com o modelo Kokoro-82M (licença Apache 2.0) e o programa kokoro-onnx (licença MIT). O modelo e o programa não vão no jogo: só o som pronto.', '> https://huggingface.co/hexgrad/Kokoro-82M', '> https://github.com/thewh1teagle/kokoro-onnx', '']
s += ['## Relevo: Terrain Tiles', '> https://github.com/tilezen/joerd/blob/master/docs/attribution.md', limpo(le(AQUI, 'avisos/relevo.txt')), '']
s += ['## Mapa', 'OpenStreetMap: © colaboradores do OpenStreetMap, dados sob a Open Database License 1.0.', '> https://opendatacommons.org/licenses/odbl/1-0/', 'Overture Maps Foundation: os temas de prédios, ruas e terreno seguem a ODbL; os lugares seguem a Community Data License Agreement Permissive 2.0 e, em parte, a Apache License 2.0.', '> https://cdla.dev/permissive-2-0/', '> https://www.apache.org/licenses/LICENSE-2.0', '']
s += ['## Modelos, movimentos e texturas', '"Nathan Animated 003", de Renderpeople: CC BY 4.0, modificado.', '> https://creativecommons.org/licenses/by/4.0/legalcode', 'MakeHuman e MPFB2 (corpos), Scitizia: pessoas (movimentos), ambientCG e Poly Haven (texturas): CC0 1.0.', '> https://creativecommons.org/publicdomain/zero/1.0/', 'Captura de movimento da CMU: uso livre, também em produto vendido; os dados em si não podem ser revendidos.', '> http://mocap.cs.cmu.edu']
t = '\n'.join(s) + '\n'
ruins = sorted({c for c in t if ord(c) > 255 and c not in '★☆→•—…✓▶–‘’“”'})
if ruins: sys.exit(f'letras que a fonte do jogo não tem: {ruins}')
open(os.path.join(RAIZ, 'cpp/data/textos/licencas.txt'), 'w', encoding='utf-8').write(t)
print(len(t.splitlines()), 'linhas,', len(t.encode()), 'bytes')
