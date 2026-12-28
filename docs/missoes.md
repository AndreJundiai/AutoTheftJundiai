# Como criar uma missão

Tudo fica em `cpp/data/missoes.lua`. Não precisa mexer no C++. A missão entra no fim da lista `missoes`; o jogo salvo guarda o `id`, então nunca mude o `id` de uma missão publicada.

```lua
{
  id = "minha_missao", titulo = "Minha Missão", recompensa = 200,
  diario = "O que aconteceu, contado pelo André. Aparece no diário depois de concluída.",
  ligacao = { de = "Marta, repórter", texto = "André, preciso de você." },
  etapas = {
    { tipo = "falar", com = "marta", distancia = 200, texto = "Encontre a Marta",
      falas = { { "marta", "Oi, André.", "acenar" }, { "andre", "Oi." } } },
    { tipo = "entrar_carro", texto = "Pegue um carro" },
    { tipo = "ir_ate", lugar = "solar", prazo = 180, texto = "Vá ao Solar do Barão" },
  },
},
```

## Etapas

| `tipo` | O que o jogador faz | Campos |
|---|---|---|
| `entrar_carro` | entra num carro | `carro` (`sedan`, `hatch`, `picape`, `taxi`, `esportivo`, `suv`, `furgao`, `moto`); `traz = true` estaciona ele perto do jogador |
| `ir_ate` | chega a um lugar | `lugar` ou `distancia`; `raio`, `prazo`, `a_pe`, `carga` (dano máximo) |
| `falar` | conversa em cena | `com`, `falas`, `lugar` ou `distancia`; `da`/`tira` (objeto), `embarca`, `desce`, `aqui` (onde foi o último encontro) |
| `coletar` | junta objetos na rua | `objeto` (`maleta`, `sacola`, `caixa_uva`, `envelope`, `marmita`, `nota`), `n`, `distancia`, `prazo` |
| `seguir` | segue um carro de longe | `distancia`, `min`, `max`, `prazo`, `conversa` |
| `perseguir` / `fugir` | fecha um carro / despista a polícia | `distancia`, `prazo` / `estrelas` |
| (nos dois de carro) | muda o carro da etapa | `veiculo = "moto"`, `nome = "a moto"` (nos avisos), `vel` (m/s) |
| `corrida` | passa por pontos | `pontos`, `prazo`; `rivais` (carros que disputam; se um chega primeiro, falha), `vel` |
| `escoltar` | protege 1 ou 2 caminhões | `lugar` ou `distancia`, `n`, `agressores` (quantos atacam, no total) |
| `despistar` | foge de carros que não são da polícia | `agressores`, `max` (metros de vantagem) |
| `comprar` | paga no caixa, a pé | `lugar`, `custo` |
| `taxi`, `esperar` | faz corridas, espera | `corridas`, `segundos` |
| `escolha` | decide | `opcoes = { { texto, etapas } }` |

Lugares: os `id` de `src/map/LugaresJundiai.json`, mais `casa`, `dom` e `caixa`. Personagens: a tabela `personagens`, no começo do arquivo.

## Falhar, decidir e lembrar

- **Ponto de retorno:** falhar volta ao começo da etapa, com o objeto na mão e quem ia junto. Se ela é de carro e vem depois de `entrar_carro`, volta para lá. É automático.
- **Decisão:** a opção escolhida fica em `decisoes.minha_missao` (1 ou 2) e vai para o jogo salvo.
- **Consequência:** `se = função` faz uma etapa existir só num caminho; `ligacao` e `diario` também podem ser função. Saves antigos não têm decisão: sempre deixe um caminho para quando ela for `nil`.

## Conferir

```bash
cd cpp/build
./atj --teste-dados                                      # roteiro, ponto de retorno e diário
ATJ_MISSOES_DE=13,13 ./atj --teste-missoes 900 /tmp/m13  # joga a missão 13 sozinho e fotografa cada conversa
ATJ_DECISOES=segunda_lista:1 ATJ_MISSOES_DE=25,25 ...    # começa com escolhas já feitas (o outro caminho da história)
ATJ_SEM_DEFESA=1 ...                                     # o jogador não reage: corrida, fuga e comboio têm de falhar
ATJ_MISSOES_INTEIRAS=1 ...                               # não pula o trajeto do comboio
```

Missão nova: acrescente o número dela na lista `foreach(parte ...)` do `cpp/CMakeLists.txt` e num grupo de `.github/workflows/cpp.yml`.
Regras das etapas com outros carros: `cpp/src/game/MissoesCarros.cpp` (velocidades e distâncias no alto). Quem põe os carros na rua: `cpp/src/game/Frota.cpp`.
Se o mapa não acha um lugar do Guia, a etapa fica esperando para sempre: confira as linhas `lugar ...` do teste (a `galeria` não é achada hoje).
O teste automático se teletransporta e pula o trajeto do `seguir`: ritmo e dificuldade só se conferem jogando.
