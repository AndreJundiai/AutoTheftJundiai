# logs/ — registros do jogo e o que se aprendeu com eles

Esta pasta guarda os **logs do jogo C++** coletados nos testes (e os que você mandar do celular ou do PC) e a
**análise** de cada um: o que deu errado e o que foi corrigido. A ideia é ir aprimorando o jogo a partir deles.

## Onde o jogo grava os logs

O jogo grava um arquivo por partida, `resenha-AAAAMMDD-HHMMSS.log`, e mantém os 10 mais novos:

| Onde | Pasta |
|---|---|
| PC (Linux/Windows) | `logs/` ao lado do executável (`atj` / `atj.exe`) |
| Celular (APK) | `Android/data/br.jundiai.autotheft.cpp/files/logs/` — dá para copiar pelo cabo USB ou por um gerenciador de arquivos |

O código está em `cpp/src/core/Log.hpp` / `Log.cpp`.

## O que vai no log

- Cabeçalho: versão (`cpp-vN`), data e se é celular ou PC.
- Tudo o que o raylib e o jogo escrevem (`TraceLog`): placa de vídeo, carregamento do mapa, do Empório da Resenha, do Nathan…
- **AVISO** e **ERRO**: arquivos que faltaram, erro no roteiro Lua das missões, NPCs sem dados etc.
- Missões: cada troca de estado (`NAO_INICIADA → EM_ANDAMENTO → CONCLUIDA`) e cada falha, com o motivo.
- Desempenho: a cada 60 s, FPS médio e pior quadro; **travadas** (quadro > 100 ms e 2,5× acima do normal do aparelho).
- **Travamento** (fechou sozinho): o sinal (`SIGSEGV`, `SIGABRT`…) e, no Linux, a pilha de chamadas.
- No fim: total de avisos, erros e travadas.

## Como mandar um log

1. Jogue até acontecer o problema (ou até o jogo fechar).
2. Pegue o arquivo mais novo da pasta acima.
3. Coloque em `logs/recebidos/` (ou mande no chat) dizendo o que aconteceu.

## Arquivos

- `ANALISE.md` — o que cada log mostrou e o que foi corrigido (o histórico de aprimoramentos).
- `coletados/` — logs das rodadas de teste feitas no servidor (demo no celular emulado, teste das 8 missões, teste do mapa).
- `recebidos/` — logs enviados de aparelhos de verdade.
