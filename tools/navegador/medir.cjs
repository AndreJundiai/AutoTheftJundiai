// Abre o jogo no Chromium como celular (toque, 800x360) e mede quadros por segundo e memória do WebAssembly.
//   node tools/navegador/medir.cjs <pasta do build-web> <porta> <foto.png>      (sem placa de vídeo o FPS só serve para comparar versões)
const {chromium}=require('playwright');const http=require('http'),fs=require('fs'),path=require('path');
const dir=process.argv[2],PORTA=+process.argv[3];const T={'.html':'text/html','.js':'text/javascript','.wasm':'application/wasm'};
const s=http.createServer((q,r)=>{const f=path.join(dir,q.url.split('?')[0]==='/'?'index.html':q.url.split('?')[0]);if(!fs.existsSync(f)){r.writeHead(404);return r.end();}
r.writeHead(200,{'Content-Type':T[path.extname(f)]||'application/octet-stream','Cross-Origin-Opener-Policy':'same-origin','Cross-Origin-Embedder-Policy':'require-corp'});fs.createReadStream(f).pipe(r);}).listen(PORTA);
(async()=>{const b=await chromium.launch({args:['--disable-dev-shm-usage','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
const c=await b.newContext({viewport:{width:800,height:360},isMobile:true,hasTouch:true});const p=await c.newPage();const L=[];p.on('console',m=>L.push(m.text()));p.on('pageerror',e=>L.push('ERRO '+e));
await p.addInitScript(()=>{const m=new Map();let ant=null;window.__f=()=>{const v=[...m.values()];m.clear();return Math.max(0,...v)};const P=WebGL2RenderingContext.prototype,bf=P.bindFramebuffer;P.bindFramebuffer=function(t,f){if(f&&f!==ant)m.set(f,(m.get(f)||0)+1);ant=f;return bf.call(this,t,f)};});
const cdp=await c.newCDPSession(p);const toca=async(x,y)=>{await cdp.send('Input.dispatchTouchEvent',{type:'touchStart',touchPoints:[{x,y}]});await p.waitForTimeout(700);await cdp.send('Input.dispatchTouchEvent',{type:'touchEnd',touchPoints:[]});};
await p.goto('http://localhost:'+PORTA+'/');await p.waitForTimeout(3000);await p.keyboard.press('Escape');await p.waitForTimeout(8000);await p.touchscreen.tap(600,82);await p.waitForTimeout(7000);
await p.screenshot({path:process.argv[4].replace('.png','-t.png')});await p.touchscreen.tap(+(process.argv[5]||165),+(process.argv[6]||327));
for(let i=0;i<+(process.argv[7]||70)&&!L.some(l=>/pessoas da rua:/.test(l));i++)await p.waitForTimeout(1000);await p.waitForTimeout(3000);
if(!process.argv[8]){await toca(400,103);await p.waitForTimeout(6000);}await p.evaluate(()=>__f());let o=[];for(let i=0;i<6;i++){await p.waitForTimeout(3000);o.push((await p.evaluate(()=>__f())/3).toFixed(1));}
console.log("HEAP MB",await p.evaluate(()=>{try{return HEAPU8.buffer.byteLength/1048576}catch(e){return ""+e}}));console.log(dir.split('/').pop(),'FPS a cada 3 s:',o.join(' '));await p.screenshot({path:process.argv[4]});
console.log(L.filter(l=>/aparelho:|qualidade automatica|ERRO|SHADER.*(ail|rror)|ERROR/.test(l)).slice(0,12).join('\n'));await b.close();s.close();})();
