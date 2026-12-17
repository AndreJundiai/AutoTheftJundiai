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
