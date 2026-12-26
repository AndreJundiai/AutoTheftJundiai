// Abre o jogo no WebKit (o motor do Safari) com identidade de iPhone, toca nos botões e tira fotos.
//   apt-get install webkit2gtk-driver
//   JSC_useSharedArrayBuffer=1 LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a dbus-run-session -- \
//     node tools/navegador/webkit.cjs <url> <foto> <segundos> [x,y,segundos antes do toque ...]
// Sem JSC_useSharedArrayBuffer o WebKit do Linux não tem memória compartilhada (o Safari tem) e o jogo para em 100%.
// Não substitui um iPhone: não mede o limite de memória nem a velocidade dele. UA=... troca a identidade. Como root: WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1.
const {spawn}=require('child_process');const fs=require('fs');const [,,URL_,FOTO,SEG,...CL]=process.argv;
const UA=process.env.UA||'Mozilla/5.0 (iPhone; CPU iPhone OS 18_5 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.5 Mobile/15E148 Safari/604.1';
const d=spawn('WebKitWebDriver',['--port=4455'],{stdio:'inherit'});const zz=ms=>new Promise(r=>setTimeout(r,ms));
const q=async(m,p,b)=>{const r=await fetch('http://127.0.0.1:4455'+p,{method:m,body:b?JSON.stringify(b):undefined});const j=await r.json();if(j.value&&j.value.error)throw Error(j.value.error+' '+j.value.message);return j.value};
(async()=>{await zz(1500);let s;try{
const v=await q('POST','/session',{capabilities:{alwaysMatch:{'webkitgtk:browserOptions':{binary:'/usr/lib/x86_64-linux-gnu/webkit2gtk-4.1/MiniBrowser',args:['--automation','--user-agent='+UA,'--geometry=844x430']}}}});
s='/session/'+v.sessionId;console.log(v.capabilities.browserName,v.capabilities.browserVersion);
const ex=(c,a=[])=>q('POST',s+'/execute/sync',{script:c,args:a});const foto=async f=>fs.writeFileSync(f,Buffer.from(await q('GET',s+'/screenshot'),'base64'));
await q('POST',s+'/url',{url:URL_});await zz(9000);
const est=()=>ex("return JSON.stringify({iso:window.crossOriginIsolated,estado:(document.getElementById('estado')||document.getElementById('erro')).textContent,toque:typeof TOQUE!=='undefined'&&TOQUE,ios:typeof IOS!=='undefined'&&IOS,w:innerWidth,h:innerHeight,deps:JSON.stringify(window.__d||null),barra:document.querySelector('#barra div').style.width,abert:document.getElementById('abertura').hidden,vt:(document.querySelector('video')||{}).currentTime,ready:(document.querySelector('video')||{}).readyState,carga:document.getElementById('carga').style.display,heap:(()=>{try{return HEAPU8.buffer.byteLength/1048576}catch(e){return ''+e}})()})");
console.log(await est());await ex("window.__e=[];for(const k of ['error','warn'])((o)=>console[k]=(...a)=>{__e.push(a.join(' ').slice(0,200));o.apply(console,a)})(console[k]);addEventListener('error',e=>__e.push(''+e.message));addEventListener('unhandledrejection',e=>__e.push('rej '+e.reason));if(!document.getElementById('abertura').hidden)document.getElementById('pular').click()");
let t=0;for(const c of [...CL,null]){const alvo=c?+c.split(',')[2]:+SEG;await zz(alvo*1000);console.log(await est());await foto(FOTO+'-'+t+++'.png');
if(c){const [x,y]=c.split(',').map(Number);console.log('toque',await ex(`const [x,y]=arguments,c=document.getElementById('canvas');const ev=(t)=>{const o={identifier:1,target:c,clientX:x,clientY:y,pageX:x,pageY:y,screenX:x,screenY:y},e=new Event(t,{bubbles:true,cancelable:true});e.touches=t=='touchend'?[]:[o];e.targetTouches=e.touches;e.changedTouches=[o];c.dispatchEvent(e);return 'ok'};const r=ev('touchstart');setTimeout(()=>ev('touchend'),500);return r`,[x,y]));}}
console.log('erros',(await ex('return __e')).filter(l=>/WARN|ERRO|rror|aparelho|qualidade|desemp|pessoas da rua|FATAL/i.test(l)).join('\n '));}catch(e){console.log('FALHA',e.message)}
if(s)await q('DELETE',s).catch(()=>{});d.kill();process.exit()})();
