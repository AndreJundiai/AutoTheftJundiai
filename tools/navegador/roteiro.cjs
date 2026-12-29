// Roda no Chromium (WebGL 2) um roteiro de teste do jogo C++, o mesmo do PC, e tira uma foto a cada tanto.
//   node tools/navegador/roteiro.cjs <pasta do build-web> <porta> <prefixo das fotos> <segundos> <a cada quantos s> ATJ_OBJETOS=1 ATJ_QUALIDADE=1 ...
// Imprime as linhas de resultado do roteiro, os erros de WebGL e os da página.
const {chromium}=require('playwright');const http=require('http'),fs=require('fs'),path=require('path');
const [dir,PORTA,pref,seg,cada,...vars]=process.argv.slice(2);const T={'.html':'text/html','.js':'text/javascript','.wasm':'application/wasm'};
const amb=Object.fromEntries(vars.map(v=>[v.slice(0,v.indexOf('=')),v.slice(v.indexOf('=')+1)]));
const s=http.createServer((q,r)=>{const f=path.join(dir,q.url.split('?')[0]==='/'?'index.html':q.url.split('?')[0]);if(!fs.existsSync(f)){r.writeHead(404);return r.end();}
let b=fs.readFileSync(f);if(f.endsWith('atj.js'))b=Buffer.concat([Buffer.from("if(typeof window!=='undefined'){Module.arguments=['--teste-mapa','600','/tmp'];Module.preRun=[].concat(Module.preRun||[],()=>{Object.assign(ENV,"+JSON.stringify(amb)+")});}\n"),b]);
r.writeHead(200,{'Content-Type':T[path.extname(f)]||'application/octet-stream','Cross-Origin-Opener-Policy':'same-origin','Cross-Origin-Embedder-Policy':'require-corp'});r.end(b);}).listen(+PORTA);
(async()=>{const b=await chromium.launch({args:['--disable-dev-shm-usage','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
const p=await(await b.newContext({viewport:{width:800,height:360}})).newPage();const L=[];p.on('console',m=>L.push(m.text()));p.on('pageerror',e=>L.push('ERRO '+e));
await p.goto('http://localhost:'+PORTA+'/');await p.waitForTimeout(3000);await p.keyboard.press('Escape');
const fim=()=>L.some(l=>/^(APROVADO|REPROVADO)/.test(l));for(let t=0,k=0;t<+seg&&!fim();t+=+cada){await p.waitForTimeout(cada*1000);await p.screenshot({path:pref+String(k++).padStart(3,'0')+'.png'});}
console.log('HEAP MB',await p.evaluate(()=>{try{return HEAPU8.buffer.byteLength/1048576}catch(e){return ''+e}}));
const R=L.filter(l=>/^(objeto|pedreira|APROV|REPROV|alocac)|ERRO|GL_INVALID|INVALID_|WebGL.*(rror|arning)|SHADER.*(ail|rror)|efeito|Effekseer/i.test(l));console.log(R.slice(0,60).join('\n'));console.log('linhas no console:',L.length,'· última:',L[L.length-1]);
await b.close();s.close();})();
