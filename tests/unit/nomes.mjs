// src/map/Nomes.js importa um JSON do jeito do Vite; no Node, o mesmo arquivo é carregado com o atributo de tipo.
import { readFileSync } from 'node:fs';
const raiz = new URL('../../', import.meta.url);
const fonte = readFileSync(new URL('src/map/Nomes.js', raiz), 'utf8').replace(/^import .*$/m, `const DADOS = ${readFileSync(new URL('cpp/data/fofoca/nomes.json', raiz), 'utf8')};`);
export const { nomeNaTela } = await import('data:text/javascript;base64,' + Buffer.from(fonte).toString('base64'));
