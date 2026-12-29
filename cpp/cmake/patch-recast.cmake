# Patch do Recast/Detour 1.6 (recebe -DPASTA=<código do Recast>; pode rodar de novo sem estragar):
# dtNavMeshQuery::raycast anda de polígono em polígono sem limite de passos. Com o raio em cima da divisa de dois polígonos, o
# arredondamento faz um mandar para o outro para sempre e o jogo congela (rodada 62 de logs/ANALISE.md). Um raio de verdade nunca
# passa duas vezes pelo mesmo polígono convexo: depois de 512 passos responde "não dá para ir reto" (t = 0), e quem pediu segue o caminho que já tem.
set(arq "${PASTA}/Detour/Source/DetourNavMeshQuery.cpp")
file(READ "${arq}" txt)
if(NOT txt MATCHES "atjPassos")
  string(REPLACE
"	while (curRef)
	{
		// Cast ray against current polygon."
"	int atjPassos = 0; // ATJ: ver cpp/cmake/patch-recast.cmake
	while (curRef)
	{
		if (++atjPassos > 512) { hit->t = 0; hit->pathCount = 1; hit->hitEdgeIndex = -1; return status; }
		// Cast ray against current polygon." novo "${txt}")
  if(novo STREQUAL txt)
    message(FATAL_ERROR "Recast: o trecho do raycast mudou; rever cpp/cmake/patch-recast.cmake")
  endif()
  file(WRITE "${arq}" "${novo}")
  message(STATUS "Recast: limite de passos no raycast (patch aplicado)")
endif()
