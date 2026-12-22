# Pessoas do jogo

As pessoas são inventadas e saem dos scripts de `tools/blender/` (ver a skill `graficos-3d`), menos o corpo do André.

| Parte | Origem | Licença |
|---|---|---|
| Corpo, formas do rosto e pesos dos ossos | MakeHuman / MPFB2 (https://github.com/makehumancommunity/mpfb2) | CC0 1.0 |
| Animações (`anim_h.glb`, `anim_m.glb`) | convertidas do pacote Scitizia: pessoas (https://github.com/kayquer/scitizia-pessoas-64) | CC0 1.0 |
| Corpo e textura do André (`andre.glb`) | "Nathan Animated 003", de Renderpeople, **modificado** (proporções, esqueleto e redução de triângulos em `tools/blender/andre.py`) | CC-BY 4.0 (https://creativecommons.org/licenses/by/4.0/) |
| Animações `conversar` a `pilotar` | feitas por script neste projeto (`tools/blender/clipes.py`) | a do projeto |
| Roupa, cabelo, sapatos, acessórios e pintura | feitos por script neste projeto | a do projeto |

O texto da CC0 está em `LICENSE.txt`. Todos usam o mesmo esqueleto de 19 ossos.
`pessoas.txt` é a lista que o jogo lê: arquivo, gênero e escala da altura.
