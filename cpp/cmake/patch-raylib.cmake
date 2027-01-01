# Patch do raylib 6.2 (roda na pasta do código do raylib, depois do download; pode rodar de novo sem estragar):
# no Android, o contexto EGL é sempre pedido como OpenGL ES 2 — mesmo compilando para ES 3.0. O jogo usa ES 3.0
# (shaders "#version 300 es", textura de profundidade da sombra), então pede a versão 3 quando for o caso.
set(arq "src/platforms/rcore_android.c")
file(READ "${arq}" txt)
string(REPLACE "EGL_CONTEXT_CLIENT_VERSION, 2," "EGL_CONTEXT_CLIENT_VERSION, (rlGetVersion() == RL_OPENGL_ES_30)? 3 : 2," novo "${txt}")
if(NOT novo STREQUAL txt)
  file(WRITE "${arq}" "${novo}")
  message(STATUS "raylib: contexto EGL ES 3 no Android (patch aplicado)")
endif()

# Navegador (Emscripten): o toque na tela não vira clique (o raylib só move o "mouse"), então os botões do
# menu — que esperam o botão esquerdo — não respondiam no celular. Igual ao Android: um dedo = botão esquerdo.
# Toque rápido (apertou e soltou entre dois quadros): a soltura fica para o quadro seguinte, senão o clique se perde.
set(arq "src/platforms/rcore_web.c")
file(READ "${arq}" txt)
set(novo "${txt}")
if(NOT txt MATCHES "atjSoltarDepois") # só uma vez (o patch pode rodar de novo)
string(REPLACE
"    // Update mouse position when single touch detected
    if (CORE.Input.Touch.pointCount == 1)
    {"
"    // ATJ: um dedo = botão esquerdo do mouse (como no Android)
    if (eventType == EMSCRIPTEN_EVENT_TOUCHSTART) { CORE.Input.Mouse.currentButtonState[MOUSE_BUTTON_LEFT] = 1; atjSoltarDepois = 0; }
    else if ((eventType == EMSCRIPTEN_EVENT_TOUCHEND) || (eventType == EMSCRIPTEN_EVENT_TOUCHCANCEL))
    {
        if ((CORE.Input.Mouse.previousButtonState[MOUSE_BUTTON_LEFT] == 0) && (CORE.Input.Mouse.currentButtonState[MOUSE_BUTTON_LEFT] == 1)) atjSoltarDepois = 1; // quadro ainda não viu o toque
        else CORE.Input.Mouse.currentButtonState[MOUSE_BUTTON_LEFT] = 0;
    }

    // Update mouse position when single touch detected
    if (CORE.Input.Touch.pointCount == 1)
    {" novo "${txt}")
string(REPLACE
"    for (int i = 0; i < MAX_MOUSE_BUTTONS; i++) CORE.Input.Mouse.previousButtonState[i] = CORE.Input.Mouse.currentButtonState[i];
"
"    for (int i = 0; i < MAX_MOUSE_BUTTONS; i++) CORE.Input.Mouse.previousButtonState[i] = CORE.Input.Mouse.currentButtonState[i];
    if (atjSoltarDepois) { CORE.Input.Mouse.currentButtonState[MOUSE_BUTTON_LEFT] = 0; CORE.Input.Touch.currentTouchState[MOUSE_BUTTON_LEFT] = 0; atjSoltarDepois = 0; } // ATJ: toque rápido
" novo "${novo}")
string(REPLACE
"    CORE.Input.Mouse.currentButtonState[button] = action;
    CORE.Input.Touch.currentTouchState[button] = action;"
"    // ATJ: soltou antes de um quadro ver o aperto (clique ou toque rápido): solta no quadro seguinte
    if ((action == 0) && (button == MOUSE_BUTTON_LEFT) && (CORE.Input.Mouse.currentButtonState[button] == 1) && (CORE.Input.Mouse.previousButtonState[button] == 0)) atjSoltarDepois = 1;
    else { CORE.Input.Mouse.currentButtonState[button] = action; CORE.Input.Touch.currentTouchState[button] = action; }" novo "${novo}")
string(REPLACE
"static EM_BOOL EmscriptenResizeCallback(int eventType, const EmscriptenUiEvent *event, void *userData);"
"static EM_BOOL EmscriptenResizeCallback(int eventType, const EmscriptenUiEvent *event, void *userData);
static int atjSoltarDepois = 0; // ATJ: soltura de toque adiada para o próximo quadro" novo "${novo}")
endif()
if(NOT novo STREQUAL txt)
  file(WRITE "${arq}" "${novo}")
  message(STATUS "raylib: toque = clique no navegador (patch aplicado)")
endif()

# Navegador: entre um quadro e outro o raylib dormia 12 ms fixos (emscripten_sleep), o que limita e engasga o
# quadro. Agora espera o próximo requestAnimationFrame: o quadro fica no ritmo da tela (vsync), sem espera extra.
file(READ "${arq}" txt)
set(novo "${txt}")
if(NOT txt MATCHES "atjEsperarQuadro")
  string(REPLACE "bool WindowShouldClose(void)
{"
"EM_ASYNC_JS(void, atjEsperarQuadro, (), { await new Promise((r) => requestAnimationFrame(() => r())); });
bool WindowShouldClose(void)
{" novo "${novo}")
  string(REPLACE "    emscripten_sleep(12);

    return false;" "    atjEsperarQuadro(); // ATJ: próximo quadro da tela

    return false;" novo "${novo}")
endif()
if(NOT novo STREQUAL txt)
  file(WRITE "${arq}" "${novo}")
  message(STATUS "raylib: quadro no ritmo do requestAnimationFrame (patch aplicado)")
endif()


# Tecla rápida: apertou e soltou entre dois quadros (computador lento, aba pesada). IsKeyPressed só comparava o estado dos dois
# quadros e perdia o aperto; a fila de teclas do próprio raylib guarda. É o mesmo cuidado que o toque e o clique já têm acima.
set(arq "src/rcore.c")
file(READ "${arq}" txt)
if(NOT txt MATCHES "ATJ: tecla rápida")
  string(REPLACE
"        if ((CORE.Input.Keyboard.previousKeyState[key] == 0) && (CORE.Input.Keyboard.currentKeyState[key] == 1)) pressed = true;
    }

    return pressed;"
"        if ((CORE.Input.Keyboard.previousKeyState[key] == 0) && (CORE.Input.Keyboard.currentKeyState[key] == 1)) pressed = true;
        // ATJ: tecla rápida
        if ((CORE.Input.Keyboard.previousKeyState[key] == 0) && (CORE.Input.Keyboard.currentKeyState[key] == 0))
            for (int i = 0; i < CORE.Input.Keyboard.keyPressedQueueCount; i++) if (CORE.Input.Keyboard.keyPressedQueue[i] == key) pressed = true;
    }

    return pressed;" novo "${txt}")
  if(novo STREQUAL txt)
    message(FATAL_ERROR "raylib: o patch da tecla rápida não achou o trecho")
  endif()
  file(WRITE "${arq}" "${novo}")
  message(STATUS "raylib: tecla rápida não se perde (patch aplicado)")
endif()
