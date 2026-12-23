# Personagens e animações: o "Mixamo" livre do projeto

Cria pessoas, põe esqueleto em corpos parados, aplica animações e muda os personagens do jogo por comando. É tudo gratuito, de código aberto, sem conta e
roda no seu computador. O Mixamo continua aceito (`mixamo.md`), mas não é mais necessário.

| No Mixamo | Aqui | Com o quê |
|---|---|---|
| Escolher um personagem | `estudio.sh personagem` | MPFB2 (MakeHuman), dados CC0 |
| Auto-rigger (marcas no corpo) | `estudio.sh rig` | juntas pela forma + pesos automáticos do Blender |
| Biblioteca de animações | `estudio.sh livres` | captura de movimento da CMU, uso livre |
| Baixar e converter | `estudio.sh animacao` | BVH, FBX, glTF/GLB e `.blend` |
| (não tem) | `--rigify` e `personagem editar` | rig com controles do Rigify, para animar à mão |

## Instalar

Linux x86_64 com GLIBC 2.28 ou mais nova. O Debian 11 tem a 2.31.

```bash
bash blender/diagnostico.sh     # o que o computador tem: placa, driver, memória, GLIBC
bash blender/instalar.sh        # sem sudo; 1,3 GB em ~/.local/share/atj-estudio
```

O instalador não mexe no sistema: traz o próprio Python 3.13, porque o do Debian 11 é o 3.9. Se faltar alguma biblioteca da área de trabalho, ele diz o `apt install` certo e para.

| Programa | Versão | De onde vem | Para quê |
|---|---|---|---|
| Blender (módulo `bpy`) | 5.3.1 | PyPI, publicado pela Blender Foundation | tudo |
| Rigify | o do Blender | já vem junto | rig de controle |
| MPFB2 | 2.0.18, commit fixo | github.com/makehumancommunity/mpfb2 | corpo humano |
| Python | 3.13 | python-build-standalone, pelo `uv` 0.14.0 | exigido pelo `bpy` 5.3 |
| glTF-Validator | 2.0.0-dev.3.10 | npm, Khronos (só se houver `npm`) | conferir os `.glb` |

**Assimp não foi instalado**: o Blender já lê e grava FBX, OBJ, BVH e glTF. GLB comprimido com Draco ou Meshopt não abre nesta versão do módulo; exporte sem compressão.

`bash blender/instalar.sh --janela` baixa também o programa com janela, de download.blender.org, e confere o SHA-256.
`bash blender/estudio.sh janela arquivo.blend` abre com o Rigify e o MPFB2 ligados. Num rig do Rigify, o Blender pergunta se pode rodar o script do arquivo: aceite nos `.blend` que você mesmo gerou, senão o painel de controles não aparece. Testado no Ubuntu 24.04, sem placa de vídeo.

## Pessoas

```bash
bash blender/estudio.sh personagem multidao 6 --semente 11                  # seis pessoas novas na rua
bash blender/estudio.sh personagem novo dona_ines m corpo.idade=0.8 cabelo.estilo=coque oculos=sim
bash blender/estudio.sh personagem modificar lu camisa.cor=#c0392b cabelo.estilo=longo
bash blender/estudio.sh personagem mostrar lu                               # todos os campos de alguém
bash blender/estudio.sh personagem editar lu                                # .blend do MPFB2 com Rigify
```

Cada comando grava a ficha (`blender/characters/NOME.json`), o modelo (`public/models/pessoas/NOME.glb`) e a linha em `pessoas.txt`, que o jogo lê ao abrir.
Quem se chama `multidao_*` anda na rua. Outros nomes ficam disponíveis para missões. A mesma semente dá sempre as mesmas pessoas. O jogo aceita até 48 modelos.

| Campo | Valores |
|---|---|
| `altura` | 0.85 a 1.12 (1 = média) |
| `pele`, `batom`, `sobrancelha`, `barbaCor` | cor `#rrggbb` |
| `corpo.idade`, `corpo.peso`, `corpo.musculo` | 0 a 1 (idade: 0 = 25 anos, 1 = idoso) |
| `cabelo.estilo` | raspado, curto, topete, medio, longo, coque, rabo, black, crespo, careca |
| `cabelo.cor`, `cabelo.compr`, `cabelo.grisalho`, `cabelo.entradas` | cor; metros; 0 a 1; 0 a 2 |
| `barba` | 0 a 1 |
| `oculos` | sim ou nao |
| `camisa.tipo` | camiseta, regata, polo, social, uniforme, jaqueta, moletom, blazer, aberta |
| `camisa.cor`, `cor2`, `cor3`, `camisa.manga`, `camisa.estampa` | cores; 0.1 (sem manga) a 1.96 (punho); listra, xadrez, flor, faixa, logo, mangas |
| `calca.tipo`, `calca.cor` | jeans, social, treino, legging |
| `saia.cor`, `saia.compr` | no lugar da calça (`calca=nada`) |
| `chapeu.tipo`, `sapato.cor` | bone, palha; cor |

O valor `nada` apaga o campo. Campo, estilo ou cor inválidos são recusados antes de gerar.

O `.blend` de `editar` tem o corpo, sem roupa e sem textura: as roupas do jogo são feitas pelos nossos scripts, não pelo MPFB2. Ele serve para animar.

## Auto-rig

```bash
bash blender/estudio.sh rig meu_corpo.glb joao h                 # só neste computador (joao.local.glb)
bash blender/estudio.sh rig meu_corpo.glb joao h --rigify        # e um .blend com controles
bash blender/estudio.sh rig meu_corpo.glb joao h --publicar --credito "Autor, CC0, https://..."
```

O corpo precisa estar **em pé e com os braços abertos**, em T ou em A. Direção e unidade não importam. Se o arquivo já tiver um esqueleto conhecido
(Mixamo, Unreal/MPFB2 "game_engine", Rigify), a pele dele é aproveitada.

Medido por `testar_auto_rig.py`, contra corpos cujo esqueleto é conhecido:

| Corpo | Pior junta de braço ou perna | Pele, andando (média) |
|---|---|---|
| MakeHuman, 6 corpos em A | até 2,8 cm | até 0,6 cm |
| MakeHuman, 6 corpos em T | até 4,3 cm (ombro) | até 2,0 cm |
| Escaneado, com roupa (Renderpeople) | 6,8 cm (quadril) | 3,0 cm |

No escaneado, quase toda a diferença é de critério: o artista pôs a coluna (8,6 cm), o quadril e o joelho em outros pontos do corpo. Os pesos sozinhos erram 0,4 cm.
Por isso o teste aceita nele até 8 cm nas juntas e 3,5 cm na pele, contra 6 e 3 cm nos outros. Com a caminhada antiga a pele dava 2,5 cm; com a da CMU, mais solta, 3,0 cm.

**Onde pode errar:** personagem de desenho animado (perna curta, cabeça grande), saia comprida, bolsa ou arma na mão. Corrija com `--marcas arquivo.json`:

```json
{"virilha": [0, 0.60, 0], "cotovelo_e": [0.42, 1.20, 0.0], "joelho_d": [-0.12, 0.35, 0.03]}
```

As medidas são as do arquivo, com os pés em y = 0, frente em +z e a esquerda da pessoa em +x. Marcas aceitas: `queixo`, `virilha` e, com `_e` ou `_d`, `ombro`, `cotovelo`, `pulso`, `joelho`, `tornozelo`.

### O protagonista

O `andre.glb` do jogo sai daqui. O esqueleto de 88 ossos do arquivo original deixava a gola da camiseta levantada; o automático não deixa.

```bash
bash blender/estudio.sh rig public/models/nathan/scene.gltf andre h --refazer --publicar --credito '"Nathan Animated 003" por Renderpeople (CC-BY 4.0), modificado'
```

## Animações

```bash
bash blender/estudio.sh livres --lista                           # o que vem da CMU
bash blender/estudio.sh livres --publicar                        # baixa, confere e grava no jogo
bash blender/estudio.sh animacao acenar meu.bvh --trecho 2 6 --ciclo 1.2 2.5
bash blender/estudio.sh animacao acenar blender/characters/joao.blend   # animado à mão no Rigify
```

Hoje vêm de captura de pessoas de verdade: **andar, correr e conversar**, com atores diferentes para homem e mulher. Os outros 21 clipes continuam os de antes.
Testei também "parado", "esperar" e "acenar" da CMU e não usei: as pessoas ficavam giradas, com o joelho dobrado ou na ponta do pé.

Para trocar um jeito de andar, mude `blender/animacoes_livres.json` (são 2.548 capturas; o índice está em `cmu-mocap-index-text.txt`, no repositório de origem).

O que a importação faz:
- acha o pedaço que melhor repete e avisa se ele não fecha;
- vira a pessoa para a frente e põe os pés no chão;
- endireita a postura e a cabeça, que na CMU vêm tortas em alguns atores;
- começa a passada com o mesmo pé dos outros clipes, para andar virar correr sem tropeço.

Sem `--publicar`, o resultado vale só no seu computador (`anim_*.local.glb`, fora do Git). Para voltar ao normal, apague esses arquivos.
`tools/blender/pessoas.py ... animacoes` refaz os clipes base; depois dele, rode `livres --publicar` de novo.

## Licenças

| O quê | Licença |
|---|---|
| Corpo e formas do MakeHuman/MPFB2 | CC0 |
| Programa MPFB2 e Blender | GPL (não vai dentro do jogo; o que eles geram é seu) |
| Captura da CMU | uso livre, inclusive comercial; pedem o crédito que está em `public/models/pessoas/CREDITOS.md` |
| Corpo que você trouxer | confira antes de publicar; `--publicar` exige `--credito` |

## Provar que funciona

```bash
bash blender/estudio.sh testar      # instalação, importador e auto-rig, cerca de 40 s
bash blender/estudio.sh validar     # todos os modelos do jogo
```

## Provar que ninguém estica

- `atj --teste-animacao PASTA [1|2|3]` testa a deformação dentro do jogo e grava fotos em `PASTA`. Precisa rodar também no modo do celular: `cmake -S cpp -B cpp/build-es -DOPENGL_VERSION="ES 3.0"`.
- `blender/scripts/testar_deformacao.py --detalhe` confere os arquivos `.glb` sem abrir o jogo.
- Clipe novo de passada passa por `tools/blender/pisada.py` (pé plantado). O jogo mede sozinho o tamanho da passada.
