# Modelos 3D com o Blender

Todos os modelos saem de scripts. O desenho fica em `tools/blender/` (formas, medidas, cores); os comandos ficam em `blender/scripts/`.
Os `.blend` em `blender/vehicles/` e `blender/environment/` são gerados junto, para quem quiser editar à mão.

## Instalar

No Linux (testado no Debian 11 e no Ubuntu 24.04), um comando instala tudo numa pasta só dele, sem `sudo`:

```bash
bash blender/instalar.sh          # Blender 5.3.1 (módulo bpy), Rigify, MPFB2 e conferência
bash blender/estudio.sh ajuda     # os comandos
```

Detalhes, versões e como criar personagens: `docs/personagens.md`. No Windows e no Mac, com Python 3.13: `pip install -r blender/requisitos.txt`.
O Blender só é preciso para **gerar** modelos, não para jogar. Nos comandos abaixo, `~/bl/bin/python` é o Python do estúdio: `bash blender/estudio.sh python SCRIPT`.

## Refazer tudo

```bash
blender --background --python blender/scripts/build_assets.py          # Blender instalado
~/bl/bin/python blender/scripts/build_assets.py                        # módulo bpy
~/bl/bin/python blender/scripts/build_assets.py --etapas rua,colisores,otimiza,valida
```

Se uma etapa falhar, o comando para, mostra o erro e sai com código 1.

| Script | O que faz | Saída |
|---|---|---|
| `generate_vehicles.py [nomes]` | 12 veículos | `cpp/data/models/carros/*.glb`, `carros.txt`, `blender/vehicles/*.blend` |
| `generate_buildings.py [peças]` | caixa-d'água, antena, ar-condicionado, portão | `cpp/data/models/rua/`, `blender/environment/` |
| `generate_urban_props.py [peças]` | semáforo, banco, orelhão, placas, lombada, rampa, posto... | idem |
| `generate_colliders.py` | caixas de colisão das peças de rua | `cpp/data/models/rua/colisores.txt` |
| `generate_lods.py arquivo.glb` | versão simples por redução automática (modelo editado à mão) | o próprio arquivo |
| `optimize_models.py` | solda vértices, tira triângulo sem área, ordena para o cache da placa | os próprios arquivos |
| `export_glb.py arquivo.blend` | `.blend` editado de volta para o jogo | `.glb` e medidas em `carros.txt` |
| `criar_personagem.py`, `auto_rig.py`, `importar_animacao.py`, `animacoes_livres.py` | pessoas, esqueleto automático e animações | ver `personagens.md` |
| `import_mixamo.py`, `retarget_animations.py` | animações e corpos do Mixamo | ver `mixamo.md` |
| `testar_estudio.py`, `testar_auto_rig.py`, `testar_mixamo.py` | provas com gabarito | só relatório |
| `validate_assets.py` | confere tudo; código 1 se houver erro | só relatório |

As pessoas saem de `tools/blender/pessoas.py`, com os dados do MakeHuman que o instalador traz.

## Editar um carro à mão

1. Abra `blender/vehicles/sedan.blend` e edite as peças.
2. `python blender/scripts/export_glb.py blender/vehicles/sedan.blend`
3. `python blender/scripts/generate_lods.py cpp/data/models/carros/sedan.glb`, se a forma mudou.
4. `python blender/scripts/optimize_models.py cpp/data/models/carros/sedan.glb` e `validate_assets.py`.

Rodar `generate_vehicles.py` depois disso **apaga a edição manual**: o que for definitivo vai para `tools/blender/carros.py`.

Hierarquia do `.blend`:

```
VehicleRoot
├─ Body, Headlights, BrakeLights, Indicator_L, Indicator_R, SteeringWheel
├─ Door_FL, Door_FR, Door_RL, Door_RR   (origem na dobradiça; os vidros Glass_* vão junto)
├─ Wheel_FL, Wheel_FR, Wheel_RL, Wheel_RR   (origem no eixo; na moto, Wheel_F e Wheel_R)
├─ DriverSeat, PassengerSeat   (posição do quadril)
├─ Body_LOD1, Wheel_LOD1   (versão de longe, escondida)
└─ Collider_Body, Collider_Cabin   (só para ver; a colisão do jogo está em CarSpec)
```

Não apague a propriedade `malha` dos objetos nem as camadas `UVMap`, `info` e `Cor`: é por elas que o jogo sabe o material e qual peça se mexe.

## Padrões

- Metros; no `.glb`, y para cima e a frente em +z. O exportador converte os eixos do Blender.
- Peças de rua: origem no chão. Carros: na base do chassi, no meio.
- **Materiais:** o jogo tem um shader só para o mundo. O número do material vai em `TEXCOORD_1.x` e a sombra de contato (AO) é calculada pelo script e gravada na cor
  do vértice. Rugosidade, brilho metálico e relevo de lataria, vidro, asfalto, reboco e telha são feitos no shader (`cpp/src/render/Fog.hpp`), **não em mapas de
  imagem**: assim um bloco inteiro da cidade é desenhado de uma vez só. No `.blend`, os materiais são Principled BSDF com valores equivalentes. Só as pessoas usam
  textura de imagem.
