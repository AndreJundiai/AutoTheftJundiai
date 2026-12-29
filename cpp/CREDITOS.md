# Créditos e licenças do jogo

O jogador vê `data/textos/creditos.txt`, `licencas.txt` (gerado por `tools/publicar/licencas.py`) e `privacidade.txt`.

## Bibliotecas

| Biblioteca | Uso no jogo | Licença | Direitos |
|---|---|---|---|
| raylib 6.2 | janela, desenho e som | zlib | Ramon Santamaria |
| Jolt Physics 5.2 | física | MIT | Jorrit Rouwe |
| Recast & Detour 1.6 | caminhos das calçadas | zlib | Mikko Mononen |
| Lua 5.4.7 | roteiro das missões | MIT | Lua.org, PUC-Rio |
| nlohmann/json 3.11.3 | leitura de dados | MIT | Niels Lohmann |
| meshoptimizer 0.22 | compactar modelos e gerar níveis de detalhe | MIT | Copyright (c) 2016-2024 Arseny Kapoulkine |
| Effekseer (código de `b5700082b49b`) | explosão, fogo e pó | MIT | Copyright (c) 2011 Effekseer Project |
| FastNoise Lite 1.1.1 | pedreira, pedras e vegetação | MIT | Copyright (c) 2020 Jordan Peck e colaboradores |

## Conteúdo

| Item | Origem | Licença |
|---|---|---|
| Rocha, terra solta, asfalto gasto e reboco velho | feitos por script neste projeto | a do projeto |
| Demais texturas do mundo | fotos de ambientCG e Poly Haven | CC0 1.0 |
| Efeitos e imagens de `data/efeitos/` | feitos por `tools/efeitos/` | a do projeto |
| Carros e peças da rua | feitos por `tools/blender/` | a do projeto |
| Pessoas e animações | ver `../public/models/pessoas/CREDITOS.md` | variadas, listadas lá |
| Mapa | colaboradores do OpenStreetMap e Overture Maps Foundation | ODbL e as da Overture |
| Relevo | Terrain Tiles (Mapzen e colaboradores, na AWS) | uma por fonte, lista em `tools/publicar/avisos/relevo.txt` |
| Vozes (rua, rádio, filmes) | geradas com Kokoro-82M (Apache 2.0); ninguém real imitado | a do projeto |
| Músicas e efeitos de som | `tools/radio/compor.py` e `audio/Som` | a do projeto |
| Letra Inter | rsms.me/inter | SIL OFL 1.1 (`data/fonts/OFL.txt`) |
| Ícones | `tools/publicar/icone.py` | a do projeto |

Material Maker não foi usado: não rodou neste ambiente. Wicked Engine, Terrain3D, Voxel Tools e ozz-animation não fazem parte do jogo.

## Texto da licença MIT (vale para as bibliotecas MIT da tabela)

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
