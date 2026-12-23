# Animações e personagens do Mixamo

> Não quer conta da Adobe? O projeto tem um caminho livre que faz o mesmo: `docs/personagens.md`.

**Situação:** o importador está pronto e testado, mas **nenhum arquivo do Mixamo está no jogo**. O download exige entrar com uma conta da Adobe, e isso só
você pode fazer. Enquanto isso o jogo usa clipes próprios para todas as ações: nada fica parado nem quebrado.

## Licença

A Adobe permite usar os personagens e animações dentro de um jogo, mas não distribuir os arquivos soltos. Este repositório é público. Por isso `mixamo/`, `*.fbx`,
`*.local.glb` e `*.local.txt` estão no `.gitignore`. Confira os termos atuais no site da Adobe antes de publicar uma versão com eles.

## O que baixar

1. Entre em mixamo.com com a sua conta da Adobe.
2. Escolha um personagem qualquer (por exemplo, *X Bot*). Use o mesmo em todas as animações.
3. Procure cada animação da tabela e baixe com: **Format** FBX Binary · **Skin** With Skin · **Frames per Second** 30 · **Keyframe Reduction** none.
   Quando houver a caixa **In Place**, marque.
4. Salve em `mixamo/animacoes/` com o nome da coluna "arquivo".

| Arquivo | Procurar por | In Place | Clipe do jogo | Quando aparece |
|---|---|---|---|---|
| `idle.fbx` | Idle | | parado | em pé |
| `walking.fbx` | Walking | sim | andar | andando |
| `running.fbx` | Running | sim | correr | correndo |
| `sprinting.fbx` | Sprint | sim | fugir | disparada e fuga |
| `jumping.fbx` | Jump | sim | pular | pulo |
| `falling.fbx` | Falling Idle | | cair | no ar |
| `landing.fbx` | Landing | | pousar | chegada ao chão |
| `turning.fbx` | Left Turn | sim | virar | girar parado, para os dois lados |
| `sitting.fbx` | Sitting Idle | | sentar | bancos e pontos de ônibus |
| `talking.fbx` | Talking | | conversar | conversas |
| `looking.fbx` | Looking Around | | olhar | parado, distraído |
| `texting.fbx` | Texting | | telefone | mexendo no celular |
| `phone.fbx` | Talking On Phone | | ligacao | falando ao celular |
| `waiting.fbx` | Waiting Idle | | espera | esperando |
| `reacting.fbx` | Reacting | | reagir | susto |
| `waving.fbx` | Waving | | acenar | cumprimento |
| `pointing.fbx` | Pointing | | apontar | missões |
| `cheering.fbx` | Cheering | | torcer | plateia |
| `victory.fbx` | Victory | | comemorar | fim de missão |
| `pushing.fbx` | Pushing | sim | empurrar | missões |

Pode baixar só algumas: as que faltarem continuam com o clipe próprio. Os nomes no site mudam às vezes; vale qualquer animação parecida, desde que o nome do arquivo seja o da tabela.
Entrar no veículo, dirigir, pilotar e deitar não estão na lista porque acompanham a porta, o volante e a queda do próprio jogo.

## Converter

```bash
python blender/scripts/import_mixamo.py --lista     # o que já está na pasta
python blender/scripts/import_mixamo.py             # converte e instala
```

Sai `public/models/pessoas/anim_h.local.glb` e `anim_m.local.glb`. O jogo (C++) usa esses arquivos sozinho quando existem; para voltar aos clipes próprios, apague os dois.

O que a conversão faz: leva cada osso do Mixamo para o esqueleto de 19 ossos do jogo, compensa a pose em T, ajusta a altura do quadril ao tamanho da perna, tira o avanço
do corpo e fecha o ciclo. A passada é medida no clipe convertido, e a velocidade da animação acompanha a do personagem, para o pé não deslizar.

### Personagem

```bash
python blender/scripts/import_mixamo.py --personagem mixamo/MeuPersonagem.fbx joana m 1.0
```

Depois crie `public/models/pessoas/pessoas.local.txt` com a linha que o comando mostra.

## Teste sem o Mixamo

`python blender/scripts/testar_mixamo.py` monta arquivos FBX com os nomes de ossos e a pose do Mixamo, converte e compara. Resultado: erro de direção dos ossos de 0,00 grau em três
clipes. **Isso não substitui um arquivo de verdade**: ainda falta provar com um download real.
