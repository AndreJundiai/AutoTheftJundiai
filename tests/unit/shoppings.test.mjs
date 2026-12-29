// Os shoppings do jogo são paródia: nenhum nome de marca real pode aparecer nos textos que o jogador vê.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const dados = JSON.parse(readFileSync(new URL('../../cpp/data/shoppings.json', import.meta.url), 'utf8'));
const REAIS = /\b(mc ?donald|burger king|bob'?s|subway|pizza hut|habib|giraffas|outback|spoleto|madero|starbucks|cacau show|kopenhagen|chiquinho|riachuelo|renner|c&a|marisa|zara|vivara|o boticário|natura|pernambucanas|casas bahia|magazine luiza|centauro|kalunga|drogasil|droga raia|smart ?fit|cin[ée]polis|moviecom|cinemark|playcenter|hot ?zone|nike|adidas|coca|pepsi|fusca|maxi shopping|jundia[ií] shopping|avengers|vingadores|duna|minions)\b/i;

test('textos dos shoppings sem marca real', () => {
  const ve = (v, onde) => { if (typeof v === 'string') assert.doesNotMatch(v, REAIS, onde); else if (v && typeof v === 'object') for (const [k, x] of Object.entries(v)) ve(x, `${onde}.${k}`); };
  ve(dados, 'shoppings');
});

test('ninguém menor de idade nos textos', () => {
  assert.doesNotMatch(JSON.stringify(dados), /crian[çc]a|menin[oa]|beb[êe]s?\b|infantil/i);
});
