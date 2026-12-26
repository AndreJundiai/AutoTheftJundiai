# Versão C++ no navegador (WebAssembly)

Publicada pelo `.github/workflows/pages.yml` em https://andrejundiai.github.io/AutoTheftJundiai/cpp/
(o jogo JavaScript continua na raiz do site).

## Compilar aqui

```sh
git clone https://github.com/emscripten-core/emsdk.git && cd emsdk && ./emsdk install 4.0.10 && ./emsdk activate 4.0.10 && source ./emsdk_env.sh
emcmake cmake -S cpp -B cpp/build-web -DCMAKE_BUILD_TYPE=Release
cmake --build cpp/build-web -j
```

A pasta `cpp/build-web/` fica pronta para servir (`index.html`, `coi-sw.js`, `atj.js`, `atj.wasm`, `atj.data`).
Precisa de HTTPS ou `localhost`, por causa do service worker.

## Como funciona

- **Laço do jogo:** o mesmo `while` do PC; o Asyncify devolve o controle ao navegador a cada quadro (raylib, `WindowShouldClose`).
- **Gráficos:** WebGL 2 = OpenGL ES 3.0, os mesmos shaders do Android (`ATJ_GLES`).
- **Threads** (mapa, física, notícias): Web Workers com memória compartilhada. O navegador só libera isso numa
  página isolada (COOP/COEP); como o GitHub Pages não manda esses cabeçalhos, o `coi-sw.js` (service worker)
  os acrescenta. Na primeira visita a página recarrega uma vez.
- **Internet:** `net/Http.cpp` usa o fetch do navegador, síncrono, só nas threads de carregamento. O cache é
  o cache HTTP do navegador (sem cópia em disco).
- **Jogo salvo e opções:** pasta `/salvo/` no IndexedDB (IDBFS), gravada a cada 5 s pela página.
- **Dados** (modelo do Nathan, fontes, Lua, Guia, NPCs): pacote `atj.data`, montado em `/assets/`.

## Limites conhecidos

- **Notícias reais:** o Google Notícias e o g1 não permitem leitura por outra página (CORS). Para funcionar no
  navegador falta uma tarefa do GitHub Actions que publique as notícias em JSON junto do site.
- Navegadores sem `SharedArrayBuffer` (aba anônima em alguns, navegadores antigos) mostram um aviso e não abrem o jogo.

## iPhone e outros celulares

- Precisa de iOS 16.4 ou mais novo (SIMD) e do Safari fora da navegação privada; no Android, Chrome, Edge, Firefox ou Samsung Internet atualizados.
- Dentro do WhatsApp, Instagram etc. o jogo não abre (sem memória compartilhada): a página mostra o botão que leva ao Safari ou ao Chrome.
- Memória: celular usa `Memoria::economia()` 1; depois de uma queda (ou com `?leve`), 2. A última etapa fica no `localStorage` (`atj-etapa`) e aparece na volta. Medidas na Rodada 28 de `logs/ANALISE.md`.
- O iPhone não tem tela cheia por botão: Compartilhar → Adicionar à Tela de Início abre sem as barras (`app.webmanifest`).
- Memória: até 1 GB pedido no celular, com tentativas menores; no Baixo o jogo usa perto de 530 MB.
- Teste no motor do Safari: `tools/navegador/webkit.cjs`.

## Vídeo de abertura

`cpp/data/video/abertura.mp4` (30 s, 1280×720, feito pelo dono do jogo) toca na página enquanto o jogo baixa. Fecha no fim, em PULAR, com Esc/Enter/Espaço,
se o navegador não souber tocar ou se a rede parar por 6 s. O jogo espera a abertura para começar. Para trocar, grave outro arquivo com o mesmo nome:

```bash
ffmpeg -i original.mp4 -map_metadata -1 -c:v libx264 -crf 28 -preset veryslow -pix_fmt yuv420p -c:a aac -b:a 112k -movflags +faststart cpp/data/video/abertura.mp4
```

No PC e no Android toca `cpp/data/video/abertura.mpg` (o mesmo vídeo em MPEG-1, lido por `ui/Abertura` com a pl_mpeg, MIT, fixa no commit `c871f2b`). Ao trocar o vídeo, refaça os dois:

```bash
ffmpeg -i original.mp4 -map_metadata -1 -c:v mpeg1video -b:v 2300k -maxrate 6M -bufsize 6M -g 48 -bf 2 -c:a mp2 -ar 44100 -ac 2 -b:a 128k -muxrate 9M -f mpeg cpp/data/video/abertura.mpg
```

`ATJ_ABERTURA=0` pula o vídeo.
