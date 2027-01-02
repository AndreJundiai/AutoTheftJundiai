# Resenha Jundiaí

Jogo de mundo aberto nas ruas de Jundiaí, por Andrezão Games. No navegador, no Android, no Windows e no Linux.

**Jogar no navegador:** https://andrejundiai.github.io/AutoTheftJundiai/
**Baixar:** a versão mais nova está em [Releases](https://github.com/AndreJundiai/AutoTheftJundiai/releases) (`ResenhaAutoJundiai.apk` para Android 8 ou mais novo).

Jogo de ficção: pessoas, lojas, filmes, rádios e notícias são inventados. Ruas, bairros e lugares públicos são os da cidade.

## Pastas

| Pasta | O que tem |
|---|---|
| `cpp/` | o jogo (código, dados e testes) — comece por `cpp/README.md` |
| `public/models/`, `src/map/*.json`, `src/npcs/profissoes.json` | modelos e dados que o jogo também usa |
| `tools/`, `blender/` | geradores de modelos, vozes, músicas, filmes, ícones e páginas do site |
| `docs/`, `logs/` | documentação e registro de cada rodada de trabalho |
| `src/`, `android/`, `desktop/` | primeira versão, em JavaScript: **descontinuada**, só histórico (`docs/versao-antiga-javascript.md`) |

## Compilar e testar

```bash
cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release && cmake --build cpp/build -j 4
cpp/testes.sh rapido   # medio, completo ou tudo
npm test               # dados, pacotes e nomes proibidos
```

Cada envio para a `main` publica só o site (`pages.yml`) e roda os testes (`cpp.yml`). O APK e as versões de computador saem à mão: aba Actions, "Resenha Jundiaí", "Run workflow".

## Assinatura do Android

Para que uma versão nova instale por cima da antiga, a chave precisa ser sempre a mesma. Crie uma vez
(`keytool -genkeypair -keystore minha.keystore -alias resenha -keyalg RSA -validity 10000`) e cadastre em
*Settings → Secrets and variables → Actions*: `ANDROID_KEYSTORE_BASE64` (o arquivo em base64), `ANDROID_KEYSTORE_PASSWORD` e
`ANDROID_KEY_ALIAS`. Nunca coloque a chave no repositório.

## Créditos, licenças e privacidade

Os textos que o jogo e o site mostram ficam em `cpp/data/textos/`. A tabela por arquivo está em `cpp/CREDITOS.md` e em
`public/models/pessoas/CREDITOS.md`. O código do projeto é de Andrezão Games; este repositório não dá licença de uso a terceiros.
