---
name: texturas-e-luz
description: Melhora o visual do mundo no jogo C++ do Auto Theft Jundiaí (texturas de parede, chão, telhado e madeira, árvores, luz, noite, reflexo, cor da imagem) comparando fotos antes e depois. Use quando pedirem gráfico melhor, textura realista, luz melhor, "nível de GTA" ou "nível de PlayStation". Para modelos de carro e pessoa, use graficos-3d.
---

# Texturas e luz

Motor próprio (C++, raylib, OpenGL 3.3 no PC e ES 3 no APK e no navegador). Não troque de motor para ganhar gráfico: o que falta costuma ser textura, luz e geometria, e trocar exige refazer o jogo e pesa mais no celular.

| O quê | Onde |
|---|---|
| Fotos de origem (CC0) | `tools/texturas/fontes.py` → `tools/texturas/fontes/` (fora do git) |
| Texturas prontas | `tools/texturas/materiais.py` → `cpp/data/materiais/` |
| Qual textura vai em cada superfície, e em que tamanho | `camadaDe()` em `cpp/src/render/Materiais.hpp` |
| Superfícies e luz: Alto e Ultra / Baixo e Médio | `cpp/src/render/Fog.hpp` / `FogLeve.hpp` |
| Relevo e divisão das fachadas | `cpp/src/map/Fachada.cpp` (mesmas medidas do bloco FACHADAS dos dois shaders) |
| Folhas recortadas e capim | `cpp/src/render/Ramos.hpp`, `cpp/src/map/Cenario.cpp` |
| Cor por hora do dia | `cpp/src/render/Timecyc.hpp` |
| Nitidez, contraste, oclusão | `cpp/src/render/Post.hpp` |

## 1. Fotografar antes de mexer

```bash
tools/texturas/comparar.sh /tmp/antes.jpg 2     # Alto; repita com 0 e 1
```

Olhe a folha e escreva os três piores defeitos. Comece por eles. Procure: superfície lisa, desenho repetido, escala errada (tijolo do tamanho de porta), cor saturada, árvore em bola, noite chapada, emenda pontilhada.

## 2. Trocar ou criar uma textura

O Python precisa de numpy e Pillow.

```bash
python tools/texturas/fontes.py tijolo                                  # baixa a foto
python tools/texturas/materiais.py cpp/data/materiais tijolo            # 512 px, sem emenda, brilho médio 0,5
```

- `_cor` tem média 0,5: o shader multiplica pela cor que o mapa pede. Foto colorida demais: ponha a camada em `PINTADAS`, que deixa só o claro e escuro.
- `_rel` leva a inclinação (vermelho e verde) e a oclusão (azul). Só Alto e Ultra carregam.
- Camada nova: acrescente em `CAMADAS` (Python) **na mesma ordem** de `Materiais.cpp`, aumente `CAMADAS` em `Materiais.hpp` e escolha onde usar em `camadaDe()`.
- A escala em `camadaDe()` é repetições por metro. Confira contra uma porta (2,1 m) na foto.

## 3. Regras

- **Licença:** só CC0 (ambientCG, Poly Haven) ou feito aqui. Nada tirado de outros jogos. Origem em `docs/assets.md` e na tela de título.
- **Custo:** Baixo e Médio fazem **uma** leitura de textura por ponto da tela. Relevo, reflexo e oclusão só em Alto e Ultra. Folha recortada (`discard`) fica na malha própria, nunca no shader do mundo.
- **Zero alocação por quadro** e textura carregada só na abertura.
- Pasta de dados nova entra em quatro lugares: `cpp/CMakeLists.txt` (navegador), `cpp/android/empacotar.sh` e os pacotes Linux e Windows em `.github/workflows/cpp.yml`.
- Não prometa nível de PlayStation 5: diga o que melhorou e o que ainda falta.

## 4. Fechar

1. Repita o `comparar.sh` nas qualidades 0, 1 e 2 e ponha lado a lado com o "antes".
2. Meça o quadro antes e depois, alternando as versões na mesma máquina (`ATJ_CELULAR=1 ATJ_QUALIDADE=0 ./atj --teste-mapa 9 PASTA`, linha `perfil`). Sem placa de vídeo, a primeira vez que cada material aparece demora: é compilação de shader, não conta.
3. Compile também para o navegador: o GLSL ES reprova coisas que o PC aceita.
4. `ctest`, `npm test`, `npm run build`; registre em `logs/ANALISE.md` com a foto em `logs/coletados/`.

## Comparar e medir um efeito sozinho (rodada 52)

| O quê | Como |
|---|---|
| Foto sem um efeito | `ATJ_EFEITOS=<máscara>`: bit desligado apaga o efeito (ordem em `render/Efeitos.hpp`; 1023 = todos) |
| Custo de cada efeito | `ATJ_DEMO=p ATJ_PAUSA=p ATJ_CUSTO=1 ATJ_FOTO_EM=1,60 ./atj`: cena parada, liga e desliga em rodízio e escreve as linhas `custo` |
| Farol e água dos pneus | `ATJ_OLHO=andando`: câmera ao lado do carro mais rápido por perto |
| No jogo | pausa → COMPARAR EFEITOS |

Efeito novo entra em `render/Efeitos.hpp` (nome e nível por qualidade) e aparece no painel e na medição sem mais nada.

Cuidados que custaram caro: o mapa é desenhado **sem mistura de cor**, e só ele pode gravar o alfa do chão molhado (`uEf.z`); o resto da cena usa o alfa para transparência.
