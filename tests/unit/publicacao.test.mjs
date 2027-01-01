// Regras da publicação: nome novo, nada de outros jogos nem de marcas reais no que o jogador recebe, e créditos obrigatórios.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, readdirSync, statSync } from 'node:fs';
import { nomeNaTela } from './nomes.mjs';

const raiz = new URL('../../', import.meta.url), ler = (p) => readFileSync(new URL(p, raiz), 'utf8');
const lista = (p) => readdirSync(new URL(p, raiz)).flatMap((n) => { const c = p + n; return statSync(new URL(c, raiz)).isDirectory() ? lista(c + '/') : [c]; });
const ANTIGO = /auto ?theft(?! ?jundiai\/)|\bgta\b|san andreas|rockstar|bela vinha|dom ol[ií]vio|vizinhadores|marmiteiros|enfarinhadas|fomes vorazes/i;
const MARCAS = /tauste|coopercica|rold[ãa]o|\bassa[ií]\b|atacad[ãa]o|\bricoy|lagoinha|mc ?donald|burger king|cacau show|lojas riachuelo|lojas renner|starbucks|carrefour|bradesco|santander|petrobras|chevrolet|volkswagen|\bfiat\b|\bopala\b|\bkombi/i;

test('nenhum nome antigo ou de outro jogo nos textos do jogo', () => {
  const textos = lista('cpp/data/').filter((f) => /\.(json|lua|txt)$/.test(f)).concat('cpp/web/index.html', 'cpp/web/app.webmanifest', 'cpp/android/AndroidManifest.xml', 'README.md', 'src/npcs/profissoes.json', 'src/map/interiores.json', 'src/map/parques.json');
  for (const f of textos) assert.doesNotMatch(ler(f).replace(/br\.jundiai\.autotheft|autotheft-save-v1/g, ''), ANTIGO, f);
});

test('o programador do notebook usa o nome de paródia escolhido pelo dono', () => {
  for (const f of ['cpp/data/claudio.json', 'cpp/src/ui/Celular.cpp', 'cpp/src/ui/Notebook.cpp', 'cpp/src/game/Programador.cpp']) assert.doesNotMatch(ler(f), /cl[áa]ud(io|e) code/i, f);
  assert.match(ler('cpp/src/ui/Celular.cpp'), /Craudinho Códi/);
});

test('nenhuma marca real nos textos', () => {
  // cpp/data/fofoca/nomes.json lista palavras que servem para RECONHECER o ramo no mapa; elas nunca aparecem na tela
  for (const f of lista('cpp/data/').filter((x) => /\.(json|lua)$/.test(x) && !x.endsWith('nomes.json'))) assert.doesNotMatch(ler(f), MARCAS, f);
});

test('filmes do cinema sem título, estúdio ou rede reais', () => {
  const reais = /Vingadores|Duna|Farofeiros|Encantadas|Jogos Vorazes|Noite Infeliz|Marvel|Disney|Arrakis|Cin[ée]polis|Moviecom|Multiplan|Vizinhadores|Marmiteiros|Enfarinhadas|Vorazes/;
  const f = lista('cpp/data/cinema/').filter((x) => x.endsWith('.json')); assert.ok(f.length >= 9);
  for (const x of f) assert.doesNotMatch(ler(x), reais, x);
});

test('modelos sem o nome antigo por dentro', () => {
  for (const f of lista('public/models/').concat(lista('cpp/data/models/')).filter((x) => x.endsWith('.glb'))) {
    const b = readFileSync(new URL(f, raiz)); assert.doesNotMatch(b.subarray(20, 20 + b.readUInt32LE(12)).toString('utf8'), ANTIGO, f);
  }
});

test('comércio real recebe nome inventado e lugar público fica com o dele', () => {
  for (const [real, tipo] of [['Tauste Supermercados', 'supermarket'], ['Drogasil', 'pharmacy'], ['Posto Shell', 'fuel']]) {
    const n = nomeNaTela(real, tipo); assert.ok(n.length > 3); assert.doesNotMatch(n, /tauste|drogasil|shell/i); assert.equal(n, nomeNaTela(real, tipo));
  }
  assert.equal(nomeNaTela('Parque da Uva', 'park'), 'Parque da Uva');
});

test('créditos obrigatórios e termos técnicos só nas licenças', () => {
  const c = ler('cpp/data/textos/creditos.txt'), l = ler('cpp/data/textos/licencas.txt'), p = ler('cpp/data/textos/privacidade.txt');
  for (const t of ['Andrezão Games', '© colaboradores do OpenStreetMap', 'openstreetmap.org/copyright', 'Overture Maps', 'OpenFreeMap', 'Terrain Tiles', 'Nathan Animated 003', 'Renderpeople', 'CC BY 4.0', 'modificado', 'creativecommons.org/licenses/by/4.0', 'mocap.cs.cmu.edu', 'EIA-0196217']) assert.ok(c.includes(t), t);
  for (const t of ['raylib', 'Jolt Physics', 'Lua', 'Recast', 'JSON for Modern', 'meshoptimizer', 'Effekseer', 'FastNoise', 'zlib', 'curl', 'Emscripten', 'Inter', 'Kokoro', 'Mapzen']) assert.ok(l.includes(t), t);
  for (const x of [c, p]) assert.doesNotMatch(x, /raylib|WebAssembly|JavaScript|C\+\+|Emscripten/);
  for (const t of ['Amazon', 'OpenStreetMap', 'GitHub']) assert.ok(p.includes(t), t);
});

test('a página do jogo não mostra termo técnico', () => {
  const h = ler('cpp/web/index.html'), visivel = h.replace(/<script>[\s\S]*<\/script>|<style>[\s\S]*<\/style>/g, '') + [...h.matchAll(/(?:estado|naoAbre)\('([^']*)'/g)].map((m) => m[1]).join('\n');
  assert.doesNotMatch(visivel, /WebAssembly|WebGL|threads|C\+\+|JavaScript|versão|\.js|FPS/i);
});

test('o erro ao abrir diz o motivo, deixa tentar de novo e a tela em pé mostra o que carrega', () => {
  const h = ler('cpp/web/index.html');
  for (const id of ['motivo', 'de-novo', 'copiar', 'link', 'mapa-texto', 'mapa-barra']) assert.ok(h.includes(`id="${id}"`), id);
  for (const m of h.matchAll(/naoAbre\((?!texto)([^\n]*)/g)) assert.match(m[1], /, (?:[^,]*não disponível'|preso|await porQueNaoBaixou|String\(w|'o aparelho)|DENTRO_DE_APP/, 'erro sem motivo: ' + m[1].slice(0, 80)); // o motivo técnico só aparece na linha própria (pedido do dono)
  assert.equal((h.match(/Resenha Jundiaí/g) || []).length >= 4 && !/content="Resenha"/.test(h), true);
  assert.equal(JSON.parse(ler('cpp/web/app.webmanifest')).short_name, 'Resenha Jundiaí');
});
