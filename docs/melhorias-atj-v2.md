# Condução, personagem e câmera no Auto Theft Jundiaí

Base analisada em `c35c2e8`. A alteração cobre o jogo JavaScript servido pelo Vite e compartilhado por Capacitor e Electron. O porte C++ tem ciclo de build próprio e ficou fora desta mudança.

## Organização e decisões

- `src/core/Game.js` coordena entrada, atualização dos atores, Rapier, câmera, sistemas de jogo, áudio, HUD e renderização. A cena temporária de reflexo libera geometria e material depois da geração do PMREM. A textura de ambiente continua compartilhada pela água e pelos veículos.
- `src/map/WorldStreamer.js` mantém o carregamento por setores, worker e descarte de colisores. A malha de altitude de `src/render/Terrain.js` continua sendo a fonte comum para desenho e amostragem na CPU. Não há dados geográficos novos no pacote. O registro de texturas procedurais remove referências ao receber dispose. O cache de resultados de movimento usa chaves fracas.
- `src/player/Vehicle.js` traduz os comandos e acumula o deslocamento para uma consulta de colisão por quadro. `src/physics/VehicleDynamics.js` calcula inclinação longitudinal e transversal nos quatro pneus, gravidade, resistência, aderência na chuva, frenagem e curso de suspensão a 120 Hz. O retorno escalar substitui o array temporário de cada passo. Tráfego e pedestres continuam usando seus controladores e níveis de detalhe.
- `src/player/Player.js` usa a distância percorrida após as colisões para sincronizar os passos. O teleporte zera inércia. `src/entities/Human.js` e `RealHuman.js` suavizam a transição entre poses.
- `src/player/CameraRig.js` inicia voltado à entrada do mercado. `src/physics/Physics.js` varre uma esfera de raio 24 cm contra os obstáculos fixos. A câmera também amostra o terreno a cada 40 cm, encurta o braço imediatamente e recupera a distância gradualmente.
- Os faróis e reflexos respondem ao ciclo de luz e à chuva. O deslocamento das sombras considera a resolução. O desgaste do asfalto é gerado no canvas existente. O perfil baixo continua sem sombras dinâmicas. Não houve alteração nos contratos de missões, eventos, persistência, controles móveis ou áudio.

![Início da partida no mapa de teste](capturas/atj-v2.png)

## Validação em Linux

Com as dependências de `npm ci` e Playwright disponível no ambiente, execute `npm test` e `npm run build`. Inicie `npm run preview -- --port 4175 --strictPort` e, em outro terminal, rode o comando abaixo.

```sh
CHROMIUM_PATH=/usr/bin/chromium SMOKE_RENDER_STRIDE=90 SMOKE_SCREENSHOT=/tmp/atj.png npm run smoke -- 'http://localhost:4175/?hora=12&mapa=teste'
```

- Passaram os seis arquivos de testes, incluindo quatro casos novos em `tests/unit/driving.test.mjs`. O build processou 109 módulos.
- O smoke passou em 40 de 40 verificações no Chromium com SwiftShader. A diferença de posição entre 30 e 120 FPS ficou em 0,000 m na precisão exibida. Após dois segundos de aceleração em rumos diferentes, as velocidades extremas foram 53,0 e 61,7 km/h no relevo sintético.
- A captura ocorreu antes de reduzir os desenhos. Com a opção de teste acima, após a introdução o Playwright chama a renderização final a cada 90 quadros, mantendo os passos de simulação. Omita as três variáveis para usar o navegador padrão do Playwright, renderizar todos os quadros e dispensar a captura.

## Limites e verificações em dispositivo

O Rapier continua no plano local dos prédios. A suspensão é uma mola amortecida da carroceria com curso limitado a 6,5 cm por sentido. As rodas continuam na malha mesclada. Não há corpos independentes de rodas nem simulação de saltos do carro. Objetos decorativos sem colisor podem ocultar a câmera.

A execução em software não mede FPS ou memória em hardware real. Permanecem por validar o APK em Android, o pacote Electron em Linux, mapas online e sombras nos perfis médio e alto. Para comparar desempenho, repetir a mesma rota, câmera e qualidade na base e na branch, registrando tempo de quadro, chamadas de desenho e contagem de geometrias e texturas após atravessar e revisitar setores.

## Segunda rodada de melhorias na mesma branch

![Carro na chuva à noite no mapa de teste](capturas/atj-chuva-noturna.png)

### O que conferir no jogo

- Dirija um cupê e depois um furgão. Compare arrancada, rolagem em curva, tempo de frenagem e retomada. O câmbio automático tem cinco marchas e ré. A barra sob o velocímetro indica o giro usado pelo som do motor.
- Use o freio de mão em movimento. As rodas traseiras travam, as lanternas acendem e as marcas desaparecem em até 13 segundos. O carro dirigido usa quatro rodas em uma malha instanciada. Os demais preservam as rodas estáticas. As luzes de freio só usam uma malha adicional quando acesas.
- Passe perto de um ônibus e observe o braço da câmera encurtar. A câmera inclina nas curvas e reage a batidas. Raspadas em outros veículos preservam velocidade tangencial.
- A pé, faça curvas correndo, salte e toque em pular pouco antes da aterrissagem. O comando fica disponível por 130 ms. Os pedestres estimam a trajetória do carro e o trânsito comum desacelera para quem atravessa.
- Durante uma perseguição, dobre uma esquina. Sem contato visual, a polícia recebe o último ponto observado e a interface mostra o tempo até perder uma estrela. Paredes com colisores fixos bloqueiam a visão. Objetos decorativos e veículos sem colisor fixo não bloqueiam a visão da polícia.
- Observe as nuvens em movimento, os detalhes nas fachadas e os rastros de luz do carro no asfalto sob chuva. Os reflexos são aproximações no material da rua. Os modelos e a campanha continuam os do projeto.

### Validação e custos

A rodada local passou nos sete arquivos de testes e no build do Vite. O smoke com a mesma configuração de renderização reduzida acima passou em 40/40 verificações. No mapa de teste o sedã atingiu 49,0 e 58,5 km/h em dois segundos entre os rumos extremos. A diferença entre 30 e 120 FPS permaneceu em 0,000 m na precisão exibida. O smoke também verifica erros de compilação de shaders do Three.js.

O ruído das nuvens usa uma textura compartilhada de 128 × 128. Os rastros usam um buffer circular com 128 segmentos no toque e 256 nos demais dispositivos. A simulação continua cinemática, com aproximações para a suspensão e impulsos entre veículos. Não há deformação da carroceria nem simulação de articulações humanas. As medições locais não permitem inferir FPS em hardware real.

### Controles e comparação de condução

O teste em Chromium com toque emulado a 915 × 412 percorreu o joystick, a rotação da câmera, a entrada no carro e a aceleração. A comparação de retângulos do HUD com todos os botões visíveis passou nas larguras de 568, 640, 740, 915 e 1024 pixels em paisagem. Corrigimos sobreposições e reduzimos a fumaça de arrancada perto da câmera.

Ensaio em Node com driveArcade a 60 Hz, piso plano seco e movimento livre simulado. A primeira coluna mede a velocidade depois de 3 s de aceleração. A segunda mede a distância desde 72 km/h até cair abaixo de 0,1 m/s com o freio de serviço.

| Modelo | Velocidade (km/h) | Frenagem (m) |
| --- | ---: | ---: |
| Todos na revisão 948c86b | 75,03 | 8,71 |
| Cupê | 92,00 | 11,86 |
| Sedã | 71,42 | 13,48 |
| Furgão | 50,84 | 16,94 |

No mesmo ambiente, a mediana de sete lotes de 45 mil atualizações do sedã passou de 0,87 para 2,22 microssegundos por quadro, incluindo a atualização das rodas na nova versão. O ensaio isola a condução e exclui o custo da consulta ao Rapier, do trânsito e do desenho pela GPU. A medição varia com a carga da máquina.
