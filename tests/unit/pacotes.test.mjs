// Os quatro pacotes do jogo C++ (navegador, APK, Linux e Windows) copiam os dados por listas próprias: arquivo novo em cpp/data
// que falte numa delas funciona no computador de quem programa e some no celular de quem joga.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, readdirSync } from 'node:fs';

const raiz = new URL('../../', import.meta.url), ler = (p) => readFileSync(new URL(p, raiz), 'utf8');
const ci = ler('.github/workflows/cpp.yml').replaceAll('\r', ''), corte = ci.indexOf('Copy-Item');
const pacotes = { navegador: ler('cpp/CMakeLists.txt'), android: ler('cpp/android/empacotar.sh'), linux: ci.slice(0, corte), windows: ci.slice(corte) };

test('todo dado de cpp/data entra nos quatro pacotes', () => {
  for (const item of readdirSync(new URL('cpp/data/', raiz))) for (const [nome, texto] of Object.entries(pacotes)) {
    if (item === 'video') { assert.doesNotMatch(texto, /data\/video|abertura\.mp/, `vídeo antigo no pacote ${nome}`); continue; } // a abertura é feita em código (ui/Abertura) até a versão nova chegar
    assert.ok(texto.includes(`data/${item}`), `${item} falta no pacote ${nome}`);
  }
});

test('dado empacotado se confere com Plataforma::existe (o FileExists do raylib não enxerga dentro do APK)', () => {
  for (const arq of ['audio/Tocador.cpp', 'render/Materiais.cpp', 'ui/Creditos.cpp']) assert.doesNotMatch(ler(`cpp/src/${arq}`), /(?<!:)\bFileExists\(/, arq);
});
