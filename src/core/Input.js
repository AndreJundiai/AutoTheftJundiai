// Teclado + mouse (pointer lock). `hit` = apertou neste quadro.
export class Input {
  constructor(dom) {
    this.keys = new Set();
    this.virtual = new Set(); // teclas "apertadas" pelos controles de toque
    this.axis = { x: 0, y: 0, active: false }; // joystick analógico (-1..1); y negativo = para frente
    this.pressed = new Set();
    this.dx = 0;
    this.dy = 0;
    addEventListener('keydown', (e) => {
      if (!this.keys.has(e.code)) this.pressed.add(e.code);
      this.keys.add(e.code);
      if (['Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'].includes(e.code)) e.preventDefault();
    });
    addEventListener('keyup', (e) => this.keys.delete(e.code));
    addEventListener('blur', () => this.keys.clear());
    // Trava do ponteiro só com MOUSE de verdade. No celular (toque), em tela cheia o Chrome do Android pode
    // aceitar a trava: aí todo toque ia para o canvas e o joystick/botões paravam de responder.
    dom.addEventListener('pointerdown', (e) => { this._lastPointer = e.pointerType; });
    dom.addEventListener('click', () => { if (this._lastPointer === 'mouse' && !matchMedia('(pointer: coarse)').matches) dom.requestPointerLock?.(); });
    document.addEventListener('pointerlockchange', () => {
      if (document.pointerLockElement && this._lastPointer !== 'mouse') document.exitPointerLock?.(); // travou por toque: solta
    });
    addEventListener('mousemove', (e) => {
      if (document.pointerLockElement === dom) {
        this.dx += e.movementX;
        this.dy += e.movementY;
      }
    });
  }
  /** Alguma das teclas (até 4) está apertada? Sem rest/some: chamado várias vezes por quadro, não aloca. */
  down(a, b, c, d) {
    const K = this.keys, V = this.virtual;
    return K.has(a) || V.has(a) || (b !== undefined && (K.has(b) || V.has(b))) || (c !== undefined && (K.has(c) || V.has(c))) || (d !== undefined && (K.has(d) || V.has(d)));
  }
  tap(code) { this.pressed.add(code); }
  hit(code) { return this.pressed.has(code); }
  endFrame() { this.pressed.clear(); this.dx = this.dy = 0; }
}
