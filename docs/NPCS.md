# NPCs com nome e fala

O jogo cria **um funcionário para cada lugar real com nome** que o mapa carregar: padaria → padeiro(a), mercado → operador(a) de caixa, posto → frentista, farmácia, bar, restaurante, banco, hospital, delegacia, escola, oficina, barbearia, loja, parque e praça. São centenas na cidade inteira.

Cada um tem nome brasileiro, idade, profissão, uniforme, turno de trabalho e falas próprias. É **sempre o mesmo NPC no mesmo lugar**, porque a semente vem do id do lugar.

- **Conversar:** chegue perto, a pé, e aperte **E**. Cada conversa traz uma fala nova. A fala muda com a hora, com a chuva e com a polícia atrás de você.
- **Desempenho:** no máximo 8 NPCs com nome existem ao mesmo tempo, os mais perto do jogador, a até 90 m. Entra ou sai um por vez, a cada 0,5 s. O desenho é o mesmo dos pedestres, sem chamada de desenho a mais. Os valores ficam em `NPC_TUNING`, no arquivo `src/npcs/NamedNpcs.js`.

## Rostos (Multiavatar)

Cada NPC tem um rosto único, desenhado pelo [Multiavatar](https://multiavatar.com) a partir do id do NPC. É sempre o mesmo rosto para o mesmo NPC, e nenhuma imagem é baixada, porque o desenho é gerado no próprio aparelho. O rosto aparece na caixa de conversa e na galeria **👥 Pessoas que você conheceu**, no menu de pausa, que fica salva no aparelho. Crédito, como pede a licença do Multiavatar: "Avatars by Multiavatar.com", que já está nos créditos da tela e do final do jogo.

### Corpo igual ao retrato

O boneco 3D sai das cores do retrato. O jogo lê o pescoço (tom de pele), a roupa e o cabelo do desenho do Multiavatar e aplica no NPC. Os **homens com nome** que estão perto do jogador usam o **modelo realista Nathan**, com a camisa, a calça do uniforme e o tom de pele do retrato dele. Eles têm prioridade sobre os pedestres comuns. Quem está longe, e as mulheres, usam o boneco leve com as mesmas cores. A troca de cor do Nathan usa um único shader para todos os NPCs, então não trava o jogo compilando shader novo.

## Criar NPCs à mão

Edite `src/npcs/npcs.json`. Cada NPC precisa de um `nome` e de onde ele fica, de um destes dois jeitos:
- `lat` e `lon`;
- `perto_de`: parte do nome de um lugar real do mapa, por exemplo `"Parque da Cidade"`.

| campo | o que é | exemplo |
|---|---|---|
| `id` | identificador único | `"tio_bene"` |
| `nome`, `sobrenome` | nome do NPC | `"Benedito"` |
| `tratamento` | aparece antes do nome | `"Seu"`, `"Dona"`, `"Tio"` |
| `genero` | `"m"` ou `"f"` | `"f"` |
| `idade` | a partir de 60 anos, o cabelo fica grisalho | `66` |
| `profissao` | uma das chaves de `PROFISSOES` em `NpcGenerator.js` | `"padeiro"`, `"frentista"`, `"vendedor"`, `"aposentado"`... |
| `local` | o texto que aparece junto da profissão | `"banca de flores da Catedral"` |
| `turno` | `"dia"` (7h–19h), `"noite"` (17h–2h) ou `"sempre"` | `"dia"` |
| `roupa` | cores em `#rrggbb`: `camisa`, `calca`, `cabelo`, `pele` | `{ "camisa": "#7b1fa2" }` |
| `falas` | frases dele. Nas falas, `{jogador}`, `{rua}`, `{local}` e `{nome}` são trocados pelo valor na hora do jogo | `["Leva uma rosa, {jogador}."]` |

Os NPCs feitos à mão aparecem junto com os gerados. Para criar uma **profissão nova**, com uniforme e falas próprias, acrescente uma entrada em `PROFISSOES` e uma regra em `professionFor` (os dois ficam em `src/npcs/NpcGenerator.js`).
