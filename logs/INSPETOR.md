# Inspetor da cidade: o que melhorar e o que acrescentar

Atualizado a cada rodada de `cpp/inspetor.sh` (pedido do dono). Tirar o que foi resolvido; pôr o que apareceu.
Última rodada: 2026-12-31 (Rodada 94).

## O que precisa melhorar
1. Calçadas com muro, poste ou objeto barrando a passagem (16 pontos; parte é falha do robô). Recuar as casas não resolveu.
2. Carros que se encostam em cruzamento cheio (5 lugares) e carro do trânsito que raspa em parede (7 lugares, 10 s ao todo).
3. Rampa de entrada de loja que avança sobre o asfalto (vista em foto, na Rua Barão de Jundiaí).
4. Carro do trânsito desenhado acima do chão num ponto da Rua Professor Dario de Queiroz.
5. Polícia que às vezes não consegue prender quem se rende (semente 3 do teste).

## O que precisa acrescentar
1. Estradas de terra: o mapa tem essa classe de via e o jogo ainda não a desenha.

## Resolvido
- 2026-12-31 (Rodada 94): ruas fechadas por parede, ladeiras acima de 35%, passageiros visíveis, moto caída no piso, estrada na Serra do Japi, bichos longe da rodovia.
- 2026-12-31 (Rodada 93): mão única real, polícia mais rápida na rodovia e fila atrás da viatura parada.
