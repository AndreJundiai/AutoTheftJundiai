---
name: graficos-3d
description: Cria e corrige os modelos 3D do Auto Theft Jundiaí (carros e pessoas) com o Blender por script. Use quando pedirem carro, NPC, pedestre, personagem, roupa, rosto ou objeto 3D melhor, novo ou com defeito (buraco, roda afundada, pele aparecendo, textura estranha).
---

# Gráficos 3D: carros e pessoas

Os modelos são **gerados por script no Blender**, nunca editados à mão. Um defeito se corrige no gerador, e o `.glb` sai de novo.

| O quê | Gerador | Saída | Quem desenha |
|---|---|---|---|
| Veículos (12 tipos) | `tools/blender/carros.py` | `cpp/data/models/carros/` | `cpp/src/game/CarModels.cpp` |
| Pessoas (46) | `blender/scripts/criar_personagem.py` → `tools/blender/pessoas.py` (+ `humano.py`, `pintura.py`) | `public/models/pessoas/` | `cpp/src/render/Multidao.cpp` |
| Objetos das pessoas e cachorro (13 peças) | `tools/blender/objetos.py` | `cpp/data/models/rua/` | `cpp/src/render/Acessorios.cpp` |
| Rua e posto (17 peças) | `tools/blender/mobiliario.py` | `cpp/data/models/rua/` | `cpp/src/map/Mobiliario.cpp` |
| Peças de prédio (4) | `tools/blender/predios.py` | `cpp/data/models/rua/` | `cpp/src/map/Mobiliario.cpp` |
| Protagonista e corpos de fora | `blender/scripts/auto_rig.py` (+ `tools/blender/andre.py`) | `public/models/pessoas/andre.glb` | `cpp/src/render/Multidao.cpp` |
| Aparência de cada pessoa | `tools/blender/catalogo.py` e `blender/characters/*.json` (só dados) | | |

Comandos prontos (gerar tudo, `.blend` editável, LOD, colisores, otimizar, validar): `blender/scripts/` e `docs/blender.md`. Pessoas, auto-rig e animações: `docs/personagens.md`. Mixamo: `docs/mixamo.md`.
Depois de gerar, rode `optimize_models.py` e `validate_assets.py`; peça de rua nova também entra no enum de `Mobiliario.hpp`, em `NOMES` e em `conferir.py`.

## 1. Preparar (uma vez por máquina)

```bash
bash blender/instalar.sh        # Blender (bpy 5.3.1), Rigify e MPFB2 em ~/.local/share/atj-estudio
```

Depois, `bash blender/estudio.sh python SCRIPT` roda qualquer script com tudo ligado. Nos exemplos abaixo, `~/bl/bin/python` é esse Python.

Carros não precisam do MakeHuman.

## 2. Gerar

```bash
~/bl/bin/python tools/blender/carros.py cpp/data/models/carros sedan picape    # sem nomes: todos
~/bl/bin/python tools/blender/pessoas.py public/models/pessoas marta tiao      # ~6 s cada; "animacoes" refaz os clipes
```

Para o conjunto inteiro, rode 3 ou 4 processos ao mesmo tempo, cada um com alguns nomes.

- **Mudar uma pessoa ou criar outra:** `bash blender/estudio.sh personagem modificar NOME campo=valor` ou `personagem novo ...`; a ficha e o `pessoas.txt` saem juntos.
- **Refazer os clipes base** (`pessoas.py ... animacoes`) apaga a captura da CMU: rode `bash blender/estudio.sh livres --publicar` depois.
- **Mudar a medida de um carro:** mude em `carros.py` **e** em `CarSpec` (`CarModels.cpp`). A colisão e a posição das rodas vêm de lá.

## 3. Olhar fora do jogo

```bash
~/bl/bin/python tools/blender/foto.py /tmp/f.png cpp/data/models/carros/sedan.glb --giro 35
~/bl/bin/python tools/blender/foto.py /tmp/f.png public/models/pessoas/marta.glb --rosto 1.6
~/bl/bin/python tools/blender/foto.py /tmp/f.png … --malha corpo_longe      # a versão simples também
python3 tools/blender/conferir.py                                           # orçamento, ossos, clipes, lista
```

Procure: buraco, serrilhado na caixa de roda, peça solta, pele atravessando a roupa, cabelo descolado, sapato torto.

## 4. Olhar dentro do jogo (obrigatório)

Compile o `cpp/` e fotografe com `./atj --teste-mapa <seg> <pasta>`, a partir de `cpp/build`:

| Variável | O que faz |
|---|---|
| `ATJ_OLHO=carro0` … `carro4` | frente de um carro estacionado (`carro0t`: a traseira) |
| `ATJ_OLHO=gente` | o pedestre mais perto, de frente |
| `ATJ_OLHO=viatura` | a viatura mais perto (chama a polícia) |
| `ATJ_OLHO=ponto` | gente sentada no ponto de ônibus |
| `ATJ_FOTO_EM=2.2,4.2` | segundos em que tira as fotos |
| `ATJ_HORA=21` | hora do dia; confira de dia **e** à noite (faróis e lanternas) |

Diálogo de missão: `ATJ_MISSOES_DE=1,1 ./atj --teste-missoes 600 <pasta>`.

Confira: pés e rodas no chão, altura ao sentar, cor da pintura, vidro, faróis à noite, sombra.

## 5. Regras

- **Orçamento** (o `conferir.py` reprova acima disso): carro 16 mil triângulos de perto e 2,2 mil de longe, 750 KB; pessoa 13 mil e 1,5 mil, 800 KB.
- **Sempre duas versões**, perto e longe. A distância da troca depende da qualidade e está em `main.cpp`.
- **Ordem das malhas é contrato:** carro = corpo perto, corpo longe, roda perto, roda longe; pessoa = perto, longe.
- **Um só material por carro.** O tipo de superfície vai em `TEXCOORD_1.x` (lataria, vidro, farol…) e a pintura em `TEXCOORD_1.y`; ver `render/Fog.hpp`.
- **Esqueleto comum de 19 ossos.** Não renomeie nem reordene: as animações são compartilhadas por gênero.
- **Licença:** só CC0 ou feito aqui. Anote a origem em `public/models/pessoas/CREDITOS.md`. Nada tirado de outros jogos.
- **Pessoas inventadas:** não copie o rosto de ninguém real. Carros sem marca nem logotipo de montadora.
- Não apague `tools/blender/clipes_base.glb`: é a fonte das animações.

## 6. Fechar

1. Meça antes e depois na mesma máquina, alternando as versões (`ATJ_PASSEIO=20`; linhas `perfil` do log).
2. `ctest`, `npm test` e `npm run build`.
3. Registre a rodada em `logs/ANALISE.md` e guarde a foto em `logs/coletados/`.

## Defeitos conhecidos

| Sintoma | Causa e correção |
|---|---|
| Rodas ou pés afundados | o asfalto é desenhado acima do chão da física: `RoadGraph::elevacao` e `PISO_RUA` |
| Rosto detalhado e corpo quadrado | a redução gastou tudo no rosto: baixe o peso do rosto em `pessoas.py` |
| Vão na barra da roupa | aumente o quanto a pele continua por baixo (`por_baixo`) |
| Barra ou manga rasgada | a redução roeu a borda: o grupo de proteção em `gera` precisa incluir as faces `aro` |
| `base.obj` não encontrado | aponte `MPFB_DADOS` para `mpfb2/src/mpfb/data` |
| `No module named 'bmesh'` | `import bpy` precisa vir antes |
