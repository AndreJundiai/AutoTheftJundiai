# Auto Theft Jundiaí — instruções do projeto

- **Fluxo de git (pedido do dono do repositório):** todo trabalho vai direto para a `main` — commit e push na `main` ao terminar cada mudança, sem branch separada e sem perguntar antes. Cada push na `main` gera o APK e a versão PC (Release `apk-vN`).
- Antes do push: `npm test` (unidade) e `npm run build`; para mudanças que o jogador vê, também `npm run smoke` e uma captura de tela.
- Jogo web (Vite 5, JavaScript, three.js, Rapier). Android: Capacitor (`android/`). PC: Electron (`desktop/`).
- Mapa só em tempo de execução (Overture Maps → OpenStreetMap → OpenFreeMap, com cache local); nada de dados geográficos embutidos.
