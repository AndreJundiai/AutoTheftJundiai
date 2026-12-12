// Service worker do Auto Theft Jundiaí (versão C++ no navegador).
// O jogo usa threads (Web Workers com memória compartilhada), e o navegador só libera isso numa página
// "isolada" (cabeçalhos COOP/COEP). O GitHub Pages não deixa configurar cabeçalhos, então este service worker
// os acrescenta às respostas das páginas desta pasta. Na primeira visita a página recarrega uma vez.
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', (e) => e.waitUntil(self.clients.claim()));

self.addEventListener('fetch', (e) => {
  const req = e.request;
  if (req.cache === 'only-if-cached' && req.mode !== 'same-origin') return;
  // só as respostas do próprio site precisam dos cabeçalhos; mapa e relevo (S3) vêm com CORS
  if (new URL(req.url).origin !== self.location.origin) return;
  e.respondWith(
    fetch(req).then((res) => {
      if (res.status === 0) return res;
      const h = new Headers(res.headers);
      h.set('Cross-Origin-Opener-Policy', 'same-origin');
      h.set('Cross-Origin-Embedder-Policy', 'require-corp');
      h.set('Cross-Origin-Resource-Policy', 'same-origin');
      return new Response(res.body, { status: res.status, statusText: res.statusText, headers: h });
    })
  );
});
