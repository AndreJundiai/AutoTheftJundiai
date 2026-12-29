# Modelos do jogo: o que existe, onde fica e quem usa

O jogo em C++ (`cpp/`) usa tudo. O jogo em JavaScript usa só as pessoas de `public/models/`.

| Pasta | O que tem | Gerador | Lido por |
|---|---|---|---|
| `cpp/data/models/carros/` | 12 veículos e `carros.txt` (dobradiça, volante e banco) | `blender/scripts/generate_vehicles.py` | `cpp/src/game/CarModels.cpp` |
| `cpp/data/models/rua/` | 17 peças de rua, 4 peças de prédio e `colisores.txt` | `generate_urban_props.py`, `generate_buildings.py`, `generate_colliders.py` | `cpp/src/map/Mobiliario.cpp`, `cpp/src/ai/Semaforos.cpp` |
| `public/models/pessoas/` | pessoas, `pessoas.txt` e animações | `blender/scripts/criar_personagem.py`, `auto_rig.py` e `animacoes_livres.py`, por cima de `tools/blender/pessoas.py`, `andre.py` e `clipes.py` | `cpp/src/render/Multidao.cpp` |
| `blender/characters/` | ficha (JSON) das pessoas criadas ou mudadas por comando | `criar_personagem.py` | `tools/blender/catalogo.py` |
| `blender/vehicles/`, `blender/environment/` | `.blend` editáveis | os mesmos scripts | só para edição |

Montado pelo próprio jogo a partir do mapa, sem modelo pronto: prédios e casas, ruas, calçadas, meio-fio, faixas de pedestre, postes e fios, muros, árvores, cobertura do posto.

## Veículos

`hatch`, `sedan`, `suv`, `picape`, `esportivo`, `taxi`, `furgao`, `moto`, `caminhao`, `onibus`, `viatura`, `ambulancia`. Desenhos próprios, sem marca real.

Cada arquivo tem 5 malhas, nesta ordem: `corpo_perto`, `vidros_perto`, `corpo_longe`, `roda_perto`, `roda_longe`.

| Malha | Triângulos |
|---|---|
| corpo de perto | 13 a 24 mil (moto: 2 mil) |
| vidros | até 1,3 mil |
| corpo de longe | 0,8 a 2,1 mil (caminhão e ônibus: até 4,3 mil) |
| roda | 960 de perto, 256 de longe |

## Atributos dos vértices

| Atributo | Uso |
|---|---|
| `POSITION`, `NORMAL` | metros, y para cima, frente em +z |
| `TEXCOORD_0` | coordenada da superfície |
| `TEXCOORD_1.x` | parte inteira: material do shader; parte decimal × 20: peça móvel (1 e 2 portas da frente, 3 volante, 4 e 5 portas de trás, 6 luz de freio, 7 e 8 setas, 9 luz sempre acesa) |
| `TEXCOORD_1.y` | 1 = recebe a cor da pintura |
| `COLOR_0` | cor e sombra de contato |

Os números dos materiais estão em `cpp/src/render/MeshData.hpp`; o desenho de cada um, em `cpp/src/render/Fog.hpp`.

## Peça de rua nova

1. Função em `tools/blender/mobiliario.py`, com versão de perto e de longe, e o nome em `PECAS_RUA`.
2. Nome no `enum` de `cpp/src/map/Mobiliario.hpp`, em `NOMES` (`Mobiliario.cpp`) e em `RUA` (`tools/blender/conferir.py`), na mesma ordem.
3. `python blender/scripts/build_assets.py --etapas rua,colisores,otimiza,valida`
4. Chamada em `cpp/src/map/ChunkBuilder.cpp`, onde ela aparece na cidade.

Cada peça é copiada para a malha do bloco, então não custa um desenho a mais, mas os triângulos somam. Peça que se repete em toda casa precisa ficar abaixo de uns 200.

## Origem e licença

As texturas do mundo no jogo C++ (`cpp/data/materiais/`) partem de fotos CC0 do ambientCG e do Poly Haven; a lista exata está em `tools/texturas/fontes.py`.

O resto é gerado aqui, menos o corpo humano do MakeHuman (CC0), parte das animações (CC0) e o corpo do André (Renderpeople, CC-BY 4.0, modificado).
Detalhes em `public/models/pessoas/CREDITOS.md`. Nada foi tirado de outros jogos.

## Abertura e frente do Empório da Resenha (2026-12-23)

- `cpp/data/video/abertura.mp4` e `.mpg`: vídeo enviado pelo dono do projeto.
- pl_mpeg (Dominic Szablewski, MIT, commit `c871f2b`): toca o `.mpg` no PC e no Android.
- Loja, folhagem, pedra, piso, vitrine e carrinhos: feitos em código neste repositório, sem arquivo de terceiros.

## Vozes (2026-12-25)

- `cpp/data/fofoca/vozes.bin`: 719 falas sintéticas em português, 10,5 MB, 22 minutos, geradas por `tools/voz/gerar.py`.
- Modelo Kokoro-82M (hexgrad, Apache 2.0) com o programa kokoro-onnx (MIT). Vozes prontas do modelo (`pf_dora`, `pm_alex`, `pm_santa`); nenhuma imita pessoa conhecida.
- `cpp/data/cinema/*.bin`: vozes dos filmes do cinema (mesmo modelo), geradas por `tools/cinema/montar.py`. Roteiro, cenários, música e efeitos são originais; os sons vêm de `tools/cinema/trilha.py`.
- O crédito aparece na tela de título. O modelo não vai no jogo, só o som gerado.
