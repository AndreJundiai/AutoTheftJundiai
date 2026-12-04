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
