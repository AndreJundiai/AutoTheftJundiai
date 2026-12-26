# Rádio do carro: como pôr as suas músicas

Tudo está em `estacoes.json`. As músicas que vêm no jogo foram compostas por programa (`tools/radio/compor.py`): são originais e podem ser usadas à vontade.

**Pôr um arquivo seu**
1. Copie o `.ogg` ou `.mp3` para esta pasta (`cpp/data/radio/`).
2. Em `faixas` da estação, acrescente: `{"titulo": "Nome", "artista": "Quem canta", "arquivo": "minha.ogg"}`.
3. Salve e envie para a `main`: o site e o APK novos saem sozinhos.

**Pôr uma rádio de verdade (link)**
Na estação, acrescente `"link": "https://..."`. Toca só no jogo do **navegador**, e só se a rádio liberar o uso em outros sites (CORS). No APK e no PC a estação continua com as faixas da lista.

**Regra:** só use música sua, com autorização por escrito ou com licença que permita uso comercial. Anote a origem em `public/models/pessoas/CREDITOS.md` ou aqui embaixo.

| Arquivo | Origem | Licença |
|---|---|---|
| todos os `.ogg` que vêm no jogo | compostos por `tools/radio/compor.py`; vozes sintéticas do Kokoro-82M (Apache 2.0) | a do projeto |
