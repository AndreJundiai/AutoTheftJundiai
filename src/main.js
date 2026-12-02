import './render/Terrain.js'; // primeiro: instala o relevo nos shaders antes de qualquer material
import './ui/hud.css';
import { Game } from './core/Game.js';
import { installMobileScreen } from './ui/MobileScreen.js';

installMobileScreen(); // celular: pede para deitar a tela e entra em tela cheia ao tocar em JOGAR

new Game().start().catch((e) => {
  console.error(e);
  document.getElementById('loading').textContent = 'Erro ao iniciar: ' + e.message;
});
