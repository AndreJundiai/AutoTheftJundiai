# Análise: motor, personagens e animação (2026-12-23)

## O projeto

| Parte | O que é |
|---|---|
| `cpp/` (jogo principal) | motor próprio em C++20, cerca de 16.600 linhas: raylib 6.2 (janela e OpenGL), Jolt 5.2 (física), Recast/Detour (caminhos), Lua (missões). Sai para Linux, Windows, Android e navegador (Emscripten) |
| `src/` (versão antiga) | JavaScript, cerca de 10.500 linhas: three.js, Rapier e Vite |
| `tools/blender/`, `blender/` | Python com Blender: geram todos os modelos |

**A engine não foi trocada.** O que faltava era a produção de personagens, que fica fora dela; o motor já lê glTF com esqueleto e anima na placa de vídeo.

## Como um personagem chega à tela

1. `pessoas.txt` lista os arquivos. `Multidao::load` lê cada `.glb` com `ModeloGltf` e recusa o que não tiver 2 malhas (perto e longe) e 19 ossos.
2. As animações ficam à parte, uma vez por gênero: `anim_h.glb` e `anim_m.glb`, com 24 clipes. Todas as pessoas do mesmo gênero dividem o mesmo repouso.
3. A cada quadro, `Multidao::desenhar` mistura dois clipes, vira a cabeça, ajusta os pés ao chão e manda 19 matrizes para o shader.
4. `Peds`, `VidaRua` e `NamedNpcs` decidem o que cada pessoa faz; só pedem um clipe pelo nome.

## Limites do sistema

| Limite | Efeito | Situação |
|---|---|---|
| Só aceitava ossos do Mixamo | animação de outra fonte não entrava | **resolvido**: BVH, FBX, GLB e Rigify |
| Corpo de fora precisava já ter esqueleto | não dava para trazer um modelo parado | **resolvido**: auto-rig |
| Só a primeira textura era lida | corpo com vários materiais saía de uma cor só | **resolvido**: vira uma textura única |
| Mudar alguém exigia editar Python | difícil para quem não programa | **resolvido**: comando e ficha JSON |
| Máximo de 32 modelos, com 31 usados | não cabia gente nova | **resolvido**: 48 |
| Mensagem de erro dos scripts se perdia | o comando parava sem dizer por quê | **resolvido** |
| 19 ossos, sem dedos e sem rosto | mão fixa, boca não mexe | continua: mais ossos pesam em cada pessoa desenhada |
| Clipes por gênero, não por pessoa | todos os homens andam igual, só muda o ritmo | continua |
| Uma chamada de desenho por pessoa | limita o tamanho da multidão | continua |

## O computador

Medido aqui, onde o trabalho foi feito: Ubuntu 24.04, GLIBC 2.39, 4 núcleos Xeon a 2,1 GHz, 16 GB, **sem placa de vídeo**.
**O seu Debian 11 não pôde ser medido**, porque nenhum computador está ligado a esta sessão. Rode `bash blender/diagnostico.sh`: ele mostra processador, memória, placa,
driver, OpenGL e GLIBC, e diz o que impede.

| Programa | GLIBC que pede | No Debian 11 (2.31) |
|---|---|---|
| Blender 5.3.1 (`bpy`) | 2.28 | funcionou, em contêiner |
| Jogo em C++ (pacote para Linux) | 2.30 | funciona |
| Python 3.13 (do `uv`) | 2.17 | funcionou, em contêiner |

O contêiner era um Debian 11 com GLIBC 2.31. As bibliotecas de vídeo e janela vieram do Ubuntu 20.04, que tem a mesma GLIBC, porque o `apt` do Debian não era acessível daqui.
