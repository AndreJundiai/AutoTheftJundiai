# Resenha Jundiaí — versão C++ (fase 1: base jogável).
# Dependências baixadas pelo CMake (FetchContent via git, versões fixas):
#   raylib 6.2 (janela, desenho, modelo glTF do Nathan com animação interpolada) · Jolt Physics v5.2.0 (carro com rodas, personagem).
cmake_minimum_required(VERSION 3.24)
project(ResenhaAutoJundiaiCpp LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# raylib
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib GIT_REPOSITORY https://github.com/raysan5/raylib.git GIT_TAG 6.2 GIT_SHALLOW TRUE
  PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/patch-raylib.cmake)
# Android (toolchain do NDK, ver android/README.md): raylib na plataforma Android com OpenGL ES 3.0
if(ANDROID)
  set(PLATFORM "Android" CACHE STRING "" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
  # Release de produção (skill cpp-android-build): -O3 e uma seção por função/dado em TUDO — jogo, raylib, Jolt,
  # Lua — para o --gc-sections do link cortar o código morto das dependências também.
  string(APPEND CMAKE_C_FLAGS_RELEASE   " -O3 -ffunction-sections -fdata-sections")
  string(APPEND CMAKE_CXX_FLAGS_RELEASE " -O3 -ffunction-sections -fdata-sections")
endif()

# Navegador (WebAssembly, Emscripten — ver web/README.md): raylib na plataforma Web com WebGL 2 (= OpenGL ES 3.0).
# Tudo (jogo e dependências) compila com -pthread: as threads do mapa, da física e das notícias viram Web Workers.
if(EMSCRIPTEN)
  set(PLATFORM "Web" CACHE STRING "" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
  # -msimd128: SIMD do WebAssembly (todos os navegadores atuais) — Jolt e o jogo usam vetores de 4 floats
  string(APPEND CMAKE_C_FLAGS " -pthread -msimd128")
  string(APPEND CMAKE_CXX_FLAGS " -pthread -msimd128")
  set(USE_WASM_SIMD ON CACHE BOOL "" FORCE)
  string(APPEND CMAKE_EXE_LINKER_FLAGS " -pthread")
  # zlib compilada aqui mesmo (como a Lua): não depende do download das "ports" do Emscripten
  FetchContent_Declare(zlib GIT_REPOSITORY https://github.com/madler/zlib.git GIT_TAG v1.3.1 GIT_SHALLOW TRUE SOURCE_SUBDIR sem-cmake)
  FetchContent_MakeAvailable(zlib)
  file(GLOB ZLIB_SRC ${zlib_SOURCE_DIR}/*.c)
  add_library(zlib_static STATIC ${ZLIB_SRC})
  target_include_directories(zlib_static PUBLIC ${zlib_SOURCE_DIR})
  target_compile_definitions(zlib_static PRIVATE HAVE_UNISTD_H)
endif()

# Jolt Physics (o CMakeLists dele fica em Build/)
set(DOUBLE_PRECISION OFF CACHE BOOL "" FORCE)
set(GENERATE_DEBUG_SYMBOLS OFF CACHE BOOL "" FORCE)
set(OVERRIDE_CXX_FLAGS OFF CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(TARGET_HELLO_WORLD OFF CACHE BOOL "" FORCE)
set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE) # mesmo runtime do jogo no Windows (/MD)
FetchContent_Declare(JoltPhysics GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git GIT_TAG v5.2.0 GIT_SHALLOW TRUE SOURCE_SUBDIR Build)

FetchContent_Declare(json GIT_REPOSITORY https://github.com/nlohmann/json.git GIT_TAG v3.11.3 GIT_SHALLOW TRUE)
set(JSON_BuildTests OFF CACHE INTERNAL "")
# Lua 5.4 (roteiros das missões): o repositório oficial não tem CMakeLists, então a biblioteca é montada aqui
FetchContent_Declare(lua GIT_REPOSITORY https://github.com/lua/lua.git GIT_TAG v5.4.7 GIT_SHALLOW TRUE SOURCE_SUBDIR sem-cmake)
# Recast & Detour (zlib): malha de navegação das calçadas e multidão com desvio (DetourCrowd) — ai/NavCalcadas
FetchContent_Declare(recastnavigation GIT_REPOSITORY https://github.com/recastnavigation/recastnavigation.git GIT_TAG v1.6.0 GIT_SHALLOW TRUE)
set(RECASTNAVIGATION_DEMO OFF CACHE BOOL "" FORCE)
set(RECASTNAVIGATION_TESTS OFF CACHE BOOL "" FORCE)
set(RECASTNAVIGATION_EXAMPLES OFF CACHE BOOL "" FORCE)
# o CMakeLists do Recast 1.6 pede cmake_minimum_required(3.0), que o CMake 4 (CI do Windows e do navegador) recusa
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)
# meshoptimizer (MIT): malhas menores no pacote do navegador e a versão de meia distância dos carros — platform/Malhas, tools/malhas
FetchContent_Declare(meshoptimizer GIT_REPOSITORY https://github.com/zeux/meshoptimizer.git GIT_TAG v0.22 GIT_SHALLOW TRUE)
# Effekseer 1.8 (MIT): explosão, fogo e pó — world/Explosoes. Pacote do código por commit (o git baixaria os exemplos por LFS); só o núcleo e o desenho em OpenGL
FetchContent_Declare(effekseer URL https://codeload.github.com/effekseer/Effekseer/tar.gz/b5700082b49bc5f919610880dafddc90211a9a4e URL_HASH SHA256=fe3d4883389eebf96698f35b303b1672210a9a74cf22b594d81a37fb01aa6a58 DOWNLOAD_NAME effekseer.tar.gz SOURCE_SUBDIR sem-cmake)
# FastNoise Lite 1.1.1 (MIT, um cabeçalho só): formato da pedreira, pedras e vegetação pela semente — world/Rocha, map/ChunkBuilder
FetchContent_Declare(fastnoiselite URL https://codeload.github.com/Auburn/FastNoiseLite/tar.gz/refs/tags/v1.1.1 URL_HASH SHA256=8b1d439af1ae88eaf8d3d0838540796dfc92ddd216230b2816f0c5bcbb3c9824 SOURCE_SUBDIR sem-cmake)
FetchContent_MakeAvailable(fastnoiselite raylib JoltPhysics json lua recastnavigation meshoptimizer effekseer)
# aqui, e não em PATCH_COMMAND: assim vale também para o código já baixado (FETCHCONTENT_SOURCE_DIR_*)
set(PASTA ${recastnavigation_SOURCE_DIR})
include(cmake/patch-recast.cmake)
set(EFK ${effekseer_SOURCE_DIR}/Dev/Cpp)
file(GLOB_RECURSE EFK_SRC ${EFK}/Effekseer/Effekseer/*.cpp ${EFK}/EffekseerRendererCommon/EffekseerRendererCommon/*.cpp ${EFK}/EffekseerRendererGL/EffekseerRendererGL/*.cpp)
add_library(effekseer_gl STATIC ${EFK_SRC})
target_include_directories(effekseer_gl SYSTEM PUBLIC ${EFK}/Effekseer ${EFK}/EffekseerRendererGL ${EFK}/EffekseerRendererCommon ${EFK} PRIVATE ${EFK}/3rdParty/stb_effekseer)
if(EMSCRIPTEN OR ANDROID OR OPENGL_VERSION STREQUAL "ES 3.0")
  target_compile_definitions(effekseer_gl PUBLIC __EFFEKSEER_RENDERER_GLES3__)
  if(NOT EMSCRIPTEN AND NOT ANDROID) # teste do modo do Android no PC: o Effekseer só inclui o EGL no aparelho
    target_compile_options(effekseer_gl PRIVATE -include EGL/egl.h -DGL_BGRA=0x80E1 -DGL_DEPTH_COMPONENT32=0x81A7)
    target_link_libraries(effekseer_gl PUBLIC EGL)
  endif()
else()
  target_compile_definitions(effekseer_gl PUBLIC __EFFEKSEER_RENDERER_GL3__)
endif()
target_compile_options(effekseer_gl PRIVATE -w)
file(GLOB LUA_SRC ${lua_SOURCE_DIR}/l*.c)
list(FILTER LUA_SRC EXCLUDE REGEX "/(lua|luac|ltests)\\.c$")
add_library(lua_static STATIC ${LUA_SRC})
target_include_directories(lua_static PUBLIC ${lua_SOURCE_DIR})
if(UNIX)
  target_compile_definitions(lua_static PRIVATE LUA_USE_POSIX)
endif()
# a textura do Nathan é JPEG; o raylib 6 vem com JPG desligado por padrão
target_compile_definitions(raylib PRIVATE SUPPORT_FILEFORMAT_JPG=1)
# folga do som: com os 10 ms de fábrica, qualquer quadro pesado (entrada no jogo) picotava. No navegador o som é misturado na thread da página: precisa de mais
if(EMSCRIPTEN)
  target_compile_definitions(raylib PRIVATE AUDIO_DEVICE_PERIOD_SIZE_IN_FRAMES=4096)
else()
  target_compile_definitions(raylib PRIVATE AUDIO_DEVICE_PERIOD_SIZE_IN_FRAMES=1024)
endif()

set(ATJ_SRC
  src/main.cpp
  src/core/AllocCounter.cpp
  src/core/Log.cpp
  src/core/CameraRig.cpp
  src/ai/Semaforos.cpp
  src/ui/Minimapa.cpp
  src/ui/Cinema.cpp
  src/viagem/CityRecipe.cpp
  src/viagem/CityGenerator.cpp
  src/viagem/TravelManager.cpp
  src/tools/TesteViagem.cpp
  src/tools/TestePedreira.cpp
  src/tools/TestePeoes.cpp
  src/tools/TesteSemente.cpp
  src/world/Rocha.cpp
  src/world/Pedreira.cpp
  src/ui/Toque.cpp
  src/ui/HudJogo.cpp
  src/ui/MapaInicio.cpp
  src/ui/Creditos.cpp
  src/physics/Physics.cpp
  src/world/World.cpp
  src/game/Vehicle.cpp
  src/game/Player.cpp
  src/game/Salvo.cpp
  src/game/Economia.cpp
  src/game/Comercio.cpp
  src/game/Convivio.cpp
  src/game/Estilo.cpp
  src/render/Pintura.cpp
  src/game/EnterExit.cpp
  src/net/Http.cpp
  src/platform/Memoria.cpp
  src/map/PMTiles.cpp
  src/map/MVT.cpp
  src/map/Lagos.cpp
  src/map/Escombros.cpp
  src/map/Jazigos.cpp
  src/map/Terrain.cpp
  src/map/ChunkBuilder.cpp
  src/map/Cenario.cpp
  src/map/Marcos.cpp
  src/map/Sitios.cpp
  src/map/Fachada.cpp
  src/map/Shopping.cpp
  src/map/Mobiliario.cpp
  src/world/Clima.cpp
  src/map/Streamer.cpp
  src/map/MapaTiles.cpp
  src/map/Endereco.cpp
  src/game/CarModels.cpp
  src/game/Guia.cpp
  src/map/Nomes.cpp
  src/ai/RoadGraph.cpp
  src/ai/Traffic.cpp
  src/ai/TrafficBatida.cpp
  src/ai/TrafficManobra.cpp
  src/ai/Corpos.cpp
  src/world/Objetos.cpp
  src/ai/Peds.cpp
  src/ai/Peoes.cpp
  src/ai/TiposRua.cpp
  src/render/Acessorios.cpp
  src/ai/NavCalcadas.cpp
  src/world/Interiores.cpp
  src/world/Serra.cpp
  src/world/Bichos.cpp
  src/world/Pets.cpp src/world/Regioes.cpp src/ai/Percepcao.cpp src/ui/Celular.cpp src/ui/Notebook.cpp src/ui/Passatempos.cpp src/game/Sinuca.cpp src/game/Truco.cpp src/game/Lazer.cpp src/game/Evolucao.cpp src/game/EventosRua.cpp src/game/Colecao.cpp src/game/Programador.cpp src/game/Aprendizado.cpp src/game/Multiverso.cpp src/game/Assistente.cpp src/ui/Mundos.cpp src/ui/Simulador.cpp src/game/Policia.cpp src/game/Carona.cpp src/game/Salas.cpp src/world/Salas.cpp src/world/PlantaCasas.cpp src/world/PlantaPrisao.cpp src/world/PlantaShopping.cpp src/world/PatioShopping.cpp src/world/GaragemShopping.cpp src/game/Estacionamento.cpp src/world/DadosShopping.cpp src/game/CentroCompras.cpp src/game/Brincadeiras.cpp src/game/Festas.cpp src/game/SalaCinema.cpp src/game/Ambientes.cpp src/game/Imoveis.cpp src/game/Trabalhos.cpp src/game/Radio.cpp src/game/Parede.cpp src/game/Culto.cpp src/game/PredioRua.cpp src/game/Aeroporto.cpp src/game/Quedas.cpp src/game/Cemiterio.cpp src/game/Campo.cpp src/game/Voo.cpp src/render/Aeronaves.cpp src/map/Aerodromo.cpp src/world/PlantaTerminal.cpp src/world/PlantaIgreja.cpp src/audio/Tocador.cpp
  src/game/Interiores.cpp
  src/world/Parques.cpp
  src/game/ParqueVivo.cpp
  src/game/EmporioVivo.cpp
  src/game/LagoVivo.cpp
  src/game/VidaRoca.cpp
  src/game/Socorro.cpp
  src/game/Fofoca.cpp
  src/game/Moradores.cpp
  src/ui/Caderno.cpp
  src/game/VidaRua.cpp
  src/game/Conversas.cpp
  src/game/Elenco.cpp
  src/render/Gente.cpp
  src/render/Pintor.cpp
  src/render/Multidao.cpp src/render/Programa.cpp src/render/Materiais.cpp
  src/render/ModeloGltf.cpp
  src/live/Noticias.cpp
  src/live/CenaReal.cpp
  src/live/Acontecimentos.cpp
  src/world/Emporio.cpp
  src/game/PlacesIndex.cpp
  src/game/Detonacao.cpp
  src/world/Explosoes.cpp
  src/game/Missions.cpp
  src/game/MissoesCarros.cpp
  src/game/Frota.cpp
  src/game/Taxi.cpp
  src/game/NamedNpcs.cpp
  src/audio/Som.cpp
  src/audio/Voz.cpp
  src/tools/TesteDados.cpp
  src/tools/TesteShopping.cpp
  src/tools/TesteCinema.cpp
  src/tools/TesteRoteiro.cpp
  src/tools/TesteFofoca.cpp
  src/tools/TesteFisica.cpp
  src/tools/TesteAnimacao.cpp
  src/platform/Plataforma.cpp
  src/platform/Aparelho.cpp
  src/platform/Malhas.cpp
)
if(ANDROID)
  # no celular o jogo é uma biblioteca (libatj.so) aberta pela NativeActivity; o raylib chama o main()
  add_library(atj SHARED ${ATJ_SRC})
else()
  add_executable(atj ${ATJ_SRC})
endif()
target_include_directories(atj PRIVATE src)
target_include_directories(atj SYSTEM PRIVATE ${fastnoiselite_SOURCE_DIR}/Cpp)
if(ANDROID OR OPENGL_VERSION STREQUAL "ES 3.0")
  target_compile_definitions(atj PRIVATE ATJ_GLES=1) # shaders "#version 300 es" (ver render/Glsl.hpp)
endif()
find_package(Threads REQUIRED)
if(EMSCRIPTEN)
  # os dados do jogo vão num pacote (atj.data) montado em /assets
  set(ATJ_WEB_DADOS ${CMAKE_BINARY_DIR}/web-dados)
  file(MAKE_DIRECTORY ${ATJ_WEB_DADOS}/models ${ATJ_WEB_DADOS}/fonts)
  file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../public/models/nathan DESTINATION ${ATJ_WEB_DADOS}/models)
  # os modelos vão compactados (cerca de 8 MB a menos para baixar): a ferramenta é compilada junto e roda no node do próprio emsdk
  add_executable(compactar ${CMAKE_CURRENT_SOURCE_DIR}/../tools/malhas/compactar.cpp src/platform/Malhas.cpp)
  target_compile_definitions(compactar PRIVATE ATJ_SO_FORMATO=1)
  target_include_directories(compactar PRIVATE src)
  target_link_libraries(compactar PRIVATE meshoptimizer nlohmann_json::nlohmann_json)
  target_link_options(compactar PRIVATE -sNODERAWFS=1 -sENVIRONMENT=node,worker -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1)
  set_target_properties(compactar PROPERTIES SUFFIX ".cjs") # o package.json do projeto diz "module": .js não abriria como CommonJS
  set(ATJ_MODELOS ${CMAKE_CURRENT_SOURCE_DIR}/../public/models/pessoas ${CMAKE_CURRENT_SOURCE_DIR}/data/models/carros ${CMAKE_CURRENT_SOURCE_DIR}/data/models/rua)
  foreach(pasta ${ATJ_MODELOS})
    get_filename_component(nome ${pasta} NAME)
    file(GLOB arquivos CONFIGURE_DEPENDS ${pasta}/*)
    add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/modelos-${nome}.ok COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:compactar> ${pasta} ${ATJ_WEB_DADOS}/models/${nome}
      COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_BINARY_DIR}/modelos-${nome}.ok DEPENDS compactar ${arquivos} VERBATIM)
    list(APPEND ATJ_MODELOS_OK ${CMAKE_BINARY_DIR}/modelos-${nome}.ok)
  endforeach()
  add_custom_target(modelos_web DEPENDS ${ATJ_MODELOS_OK})
  add_dependencies(atj modelos_web)
  set_property(TARGET atj APPEND PROPERTY LINK_DEPENDS "${ATJ_MODELOS_OK}")
  file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/data/fonts/ DESTINATION ${ATJ_WEB_DADOS}/fonts)
  file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/data/fofoca ${CMAKE_CURRENT_SOURCE_DIR}/data/materiais ${CMAKE_CURRENT_SOURCE_DIR}/data/radio ${CMAKE_CURRENT_SOURCE_DIR}/data/cidades ${CMAKE_CURRENT_SOURCE_DIR}/data/efeitos ${CMAKE_CURRENT_SOURCE_DIR}/data/textos DESTINATION ${ATJ_WEB_DADOS})
  # cinema: roteiros, música e cenários vão junto; as vozes dos filmes ficam ao lado da página e só descem para quem compra ingresso
  file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/data/cinema DESTINATION ${ATJ_WEB_DADOS} PATTERN "*.bin" EXCLUDE)
  file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/data/cinema DESTINATION ${CMAKE_BINARY_DIR} FILES_MATCHING PATTERN "*.bin")
  file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../src/map/LugaresJundiai.json ${CMAKE_CURRENT_SOURCE_DIR}/../src/map/interiores.json ${CMAKE_CURRENT_SOURCE_DIR}/../src/map/parques.json ${CMAKE_CURRENT_SOURCE_DIR}/../src/npcs/profissoes.json
            ${CMAKE_CURRENT_SOURCE_DIR}/data/missoes.lua ${CMAKE_CURRENT_SOURCE_DIR}/data/noticias.json ${CMAKE_CURRENT_SOURCE_DIR}/data/mapa.json ${CMAKE_CURRENT_SOURCE_DIR}/data/economia.json ${CMAKE_CURRENT_SOURCE_DIR}/data/imoveis.json ${CMAKE_CURRENT_SOURCE_DIR}/data/quedas.json ${CMAKE_CURRENT_SOURCE_DIR}/data/claudio.json ${CMAKE_CURRENT_SOURCE_DIR}/data/trabalhos.json ${CMAKE_CURRENT_SOURCE_DIR}/data/visual.json ${CMAKE_CURRENT_SOURCE_DIR}/data/igreja.json ${CMAKE_CURRENT_SOURCE_DIR}/data/shoppings.json ${CMAKE_CURRENT_SOURCE_DIR}/data/aeroporto.json ${CMAKE_CURRENT_SOURCE_DIR}/data/celular.json ${CMAKE_CURRENT_SOURCE_DIR}/data/viagem.json DESTINATION ${ATJ_WEB_DADOS})
  set_target_properties(atj PROPERTIES SUFFIX ".js")
  target_link_options(atj PRIVATE
    -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFETCH=1
    # o laço do jogo é um while() comum: o Asyncify devolve o controle ao navegador a cada quadro (raylib)
    -sASYNCIFY=1 -sASYNCIFY_IGNORE_INDIRECT=1 -sASYNCIFY_STACK_SIZE=65536
    # teto de 2 GB; a página (web/) cria a memória e limita a 1 GB no celular
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=268435456 -sMAXIMUM_MEMORY=2147483648
    -sSTACK_SIZE=4194304 -sDEFAULT_PTHREAD_STACK_SIZE=2097152 -sPTHREAD_POOL_SIZE=8
    -sEXIT_RUNTIME=0 -sFORCE_FILESYSTEM=1 -lidbfs.js
    -sEXPORTED_RUNTIME_METHODS=FS,IDBFS -sENVIRONMENT=web,worker
    --preload-file ${ATJ_WEB_DADOS}@/assets)
  target_link_libraries(atj PRIVATE raylib Jolt zlib_static Threads::Threads nlohmann_json::nlohmann_json lua_static meshoptimizer effekseer_gl Recast Detour DetourCrowd)
  target_compile_definitions(atj PRIVATE ATJ_GLES=1)
  # página e service worker ao lado do atj.js (pasta pronta para publicar)
  add_custom_command(TARGET atj POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy
    ${CMAKE_CURRENT_SOURCE_DIR}/web/coi-sw.js ${CMAKE_CURRENT_SOURCE_DIR}/web/app.webmanifest ${CMAKE_CURRENT_SOURCE_DIR}/../public/icons/icon-192.png ${CMAKE_CURRENT_SOURCE_DIR}/../public/icons/icon-512.png ${CMAKE_BINARY_DIR})
else()
find_package(ZLIB REQUIRED)
endif()
if(EMSCRIPTEN)
elseif(ANDROID)
  # HTTP pelo próprio Android (JNI → HttpURLConnection): sem curl; zlib vem do NDK
  target_include_directories(atj PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue)
  target_link_options(atj PRIVATE -u ANativeActivity_onCreate)
  # Símbolos ocultos como numa DLL do Windows: a NativeActivity só procura ANativeActivity_onCreate (JNIEXPORT no
  # native_app_glue, mantido pelo -u acima). Código morto fora, sem tabela de símbolos/debug, e ELF alinhado a
  # páginas de 16 KB (exigência do Android 15+ / Google Play).
  set_target_properties(atj PROPERTIES CXX_VISIBILITY_PRESET hidden C_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
  target_link_options(atj PRIVATE $<$<CONFIG:Release>:-Wl,--gc-sections> $<$<CONFIG:Release>:-Wl,--strip-all> -Wl,-z,max-page-size=16384)
  # LTO no código do jogo (equivalente ao /GL + /LTCG do Release do Windows)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT atj_ipo OUTPUT atj_ipo_msg LANGUAGES CXX)
  if(atj_ipo)
    set_property(TARGET atj PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
  else()
    message(STATUS "LTO indisponível no Android: ${atj_ipo_msg}")
  endif()
  target_link_libraries(atj PRIVATE raylib Jolt ZLIB::ZLIB Threads::Threads nlohmann_json::nlohmann_json lua_static meshoptimizer effekseer_gl Recast Detour DetourCrowd android log EGL GLESv3)
else()
  find_package(CURL REQUIRED)
  target_link_libraries(atj PRIVATE raylib Jolt CURL::libcurl ZLIB::ZLIB Threads::Threads nlohmann_json::nlohmann_json lua_static meshoptimizer effekseer_gl Recast Detour DetourCrowd)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT EMSCRIPTEN)
  target_link_options(atj PRIVATE -rdynamic) # nomes de função no rastreamento de alocações (ATJ_RASTREAR)
endif()
if(NOT MSVC)
  target_compile_options(atj PRIVATE -Wall -Wextra -Wno-missing-field-initializers -Werror=format-security -Werror=narrowing) # o NDK do Android já reprova isto: descobrir aqui, não no GitHub
endif()
# o modelo do Nathan e os dados vêm do jogo web (mesmo repositório)
set(ATJ_VERSAO "dev" CACHE STRING "versao gravada nos logs (o CI passa cpp-vN)")
target_compile_definitions(atj PRIVATE ATJ_VERSAO="${ATJ_VERSAO}")
if(EMSCRIPTEN)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/web/index.html ${CMAKE_BINARY_DIR}/index.html @ONLY)
endif()
target_compile_definitions(atj PRIVATE ATJ_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/../public" ATJ_DATA="${CMAKE_CURRENT_SOURCE_DIR}/../src/map" ATJ_NPCS="${CMAKE_CURRENT_SOURCE_DIR}/../src/npcs" ATJ_MISSOES="${CMAKE_CURRENT_SOURCE_DIR}/data")

if(NOT ANDROID AND NOT EMSCRIPTEN) # os testes rodam no PC (precisam de tela e do executável)
add_executable(compactar EXCLUDE_FROM_ALL ../tools/malhas/compactar.cpp src/platform/Malhas.cpp) # cmake --build cpp/build --target compactar
target_compile_definitions(compactar PRIVATE ATJ_SO_FORMATO=1)
target_include_directories(compactar PRIVATE src)
target_link_libraries(compactar PRIVATE meshoptimizer nlohmann_json::nlohmann_json)
enable_testing()
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste)
# teste automático: roteiro andar → entrar no carro → dirigir → sair; falha se alocar no loop ou se a
# troca de estado não acontecer. Precisa de tela (use xvfb-run num servidor sem monitor).
# dados do mapa real (Overture + relevo), sem janela; precisa de internet na 1ª vez (depois usa o cache)
add_test(NAME dados_mapa_real COMMAND atj --teste-dados)
set_tests_properties(dados_mapa_real PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa")
# dirigibilidade: ladeiras de 8, 15 e 20 graus, topo, freada e arrancada de cada carro (sem janela, segundos)
add_test(NAME fisica_ladeiras COMMAND atj --teste-fisica)
set_tests_properties(fisica_ladeiras PROPERTIES ENVIRONMENT "ATJ_SEM_DESENHO=1") # física sem threads extras: 6x mais rápida com um carro só
# homem elástico: pele da placa x processador, 1/10/30/50 pessoas, plano e ladeira, 12 a 144 quadros/s (rodar também no build ES)
foreach(parte 1 2 3)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-animacao-${parte})
  add_test(NAME animacao_${parte} COMMAND atj --teste-animacao ${CMAKE_BINARY_DIR}/teste-animacao-${parte} ${parte})
  set_tests_properties(animacao_${parte} PROPERTIES TIMEOUT 600)
endforeach()
add_test(NAME roteiro_entrar_sair COMMAND atj --teste 14 ${CMAKE_BINARY_DIR}/teste)
set_tests_properties(roteiro_entrar_sair PROPERTIES ENVIRONMENT "ATJ_DESENHA_CADA=8")
# o mesmo com a moto: monta com E, anda, faz curva, freia e desce
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-moto)
add_test(NAME roteiro_moto COMMAND atj --teste 16 ${CMAKE_BINARY_DIR}/teste-moto)
set_tests_properties(roteiro_moto PROPERTIES ENVIRONMENT "ATJ_VEICULO=7;ATJ_DESENHA_CADA=8")
# bicicleta, caminhão e trator: subir, andar, fazer curva, frear e descer
foreach(v "8;bicicleta" "9;caminhao" "10;trator")
  list(GET v 0 i)
  list(GET v 1 nome)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-${nome})
  add_test(NAME roteiro_${nome} COMMAND atj --teste 20 ${CMAKE_BINARY_DIR}/teste-${nome})
  set_tests_properties(roteiro_${nome} PROPERTIES ENVIRONMENT "ATJ_VEICULO=${i};ATJ_DESENHA_CADA=8")
endforeach()
# o mesmo roteiro no MAPA REAL de Jundiaí (blocos em threads, relevo, ruas, prédios); usa o cache depois da 1ª vez
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-mapa)
add_test(NAME roteiro_mapa_real COMMAND atj --teste-mapa 32 ${CMAKE_BINARY_DIR}/teste-mapa)
set_tests_properties(roteiro_mapa_real PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_DESENHA_CADA=8" TIMEOUT 600)
# pega uma moto que está passando no trânsito, no mapa real, anda e desce (o veículo não pode ser arremessado nem cair do mapa)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-pega)
add_test(NAME roteiro_pega_moto COMMAND atj --teste-mapa 24 ${CMAKE_BINARY_DIR}/teste-pega)
set_tests_properties(roteiro_pega_moto PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_VEICULO=7;ATJ_PEGA=1;ATJ_FROTA=11;ATJ_QUALIDADE=0;ATJ_TELA=640x360;ATJ_DESENHA_CADA=8" TIMEOUT 600)
# bairro vivo: gente entra, é atendida e sai das lojas por 10 minutos sem travar nem atravessar parede (perto do Empório, no Centro, no hospital e no teatro); atropelo em 3 velocidades, esquiva e ambulância; batidas em parede, poste, árvore, trânsito e objetos; tombos do jogador;
# o jogador entra andando num lugar de cada tipo (também os do Centro), usa a ação e sai
foreach(t "npcs-rapido,100,ATJ_SEM_MALHAS=1|ATJ_NPCS_SEG=40|ATJ_NPCS_MEDE=multidao:20" "npcs-longo-50,700,ATJ_SEM_MALHAS=1|ATJ_NPCS_MEDE=longo:50" "npcs-longo-20,700,ATJ_SEM_MALHAS=1|ATJ_NPCS_MEDE=longo:20" "npcs-longo-1,700,ATJ_SEM_MALHAS=1|ATJ_NPCS_MEDE=longo:1"
    "npcs-multidao,300,ATJ_SEM_MALHAS=1|ATJ_NPCS_MEDE=multidao:50" "npcs-tiroteio,300,ATJ_SEM_MALHAS=1|ATJ_NPCS_MEDE=tiroteio:50" "npcs-perseguicao,300,ATJ_SEM_MALHAS=1|ATJ_NPCS_MEDE=perseguicao:50" "npcs-travado,300,ATJ_SEM_MALHAS=1|ATJ_NPCS_MEDE=travado:50"
    "lojas,2400,ATJ_SEM_MALHAS=1|ATJ_TESTE_LOJAS=1" "centro,2400,ATJ_SEM_MALHAS=1|ATJ_TESTE_LOJAS=catedral" "hospital,2400,ATJ_SEM_MALHAS=1|ATJ_TESTE_LOJAS=sao-vicente" "teatro,2400,ATJ_SEM_MALHAS=1|ATJ_TESTE_LOJAS=polytheama"
          "atropelo,300,ATJ_ATROPELA=1" "lugares,1200,ATJ_TESTE_LUGARES=1|ATJ_FOFOCA=1" "batidas,200,ATJ_BATIDAS=1" "tombos,200,ATJ_TOMBOS=1" "objetos,200,ATJ_OBJETOS=1" "pedreira,300,ATJ_PEDREIRA=1" "briga,400,ATJ_BRIGA=1" "roca,500,ATJ_ROCA=1" "jogada,500,ATJ_JOGADA=1" "preso,500,ATJ_PRESO=1" "sobreposto,500,ATJ_SOBREPOSTO=1" "relogio,300,ATJ_RELOGIO=1" "hud,300,ATJ_HUD=1" "policia,900,ATJ_POLICIA=1" "internacao,400,ATJ_HOSPITAL=1" "casas,600,ATJ_CASAS=1" "convivio,400,ATJ_CONVIVIO=1" "prisao,900,ATJ_PRISAO=1" "imoveis,900,ATJ_IMOVEIS=1" "trabalhos,900,ATJ_TRABALHOS=1" "corrida,900,ATJ_CARONA=1" "programador,400,ATJ_PROGRAMADOR=1" "passatempos,300,ATJ_PASSATEMPOS=1" "lazer,400,ATJ_LAZER=1" "nado,300,ATJ_NADO=1" "queda,400,ATJ_QUEDA=1" "rota,400,ATJ_QUEDA=2" "evolucao,300,ATJ_EVOLUCAO=1" "eventos,600,ATJ_EVENTOS=1" "colecao,1500,ATJ_COLECAO=1" "shopping-andares,500,ATJ_LEVAR=jundiai-shopping|ATJ_TESTE_SHOPPING=andares" "shopping-atividades,500,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=atividades" "shopping-entra,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=entra" "shopping-compra,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=compra" "shopping-guardas,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=guardas" "shopping-estaciona,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=estaciona" "shopping-fura,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=fura" "shopping-cinema,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=cinema" "shopping-aqui,400,ATJ_LEVAR=jundiai-shopping|ATJ_TESTE_SHOPPING=aqui" "shopping-garagem,400,ATJ_LEVAR=jundiai-shopping|ATJ_TESTE_SHOPPING=garagem" "radio,120,ATJ_RADIO=1" "igreja,600,ATJ_IGREJA=1" "aeroporto,1200,ATJ_AEROPORTO=1" "celular,700,ATJ_CELULAR_APP=1" "npcs,500,ATJ_SEM_MALHAS=1|ATJ_NPCS_TESTE=1" "movimento,200,ATJ_SEM_MALHAS=1|ATJ_MOVIMENTO=1" "shopping-boliche,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=boliche" "shopping-fichas,400,ATJ_LEVAR=jundiai-shopping|ATJ_TESTE_SHOPPING=fichas" "shopping-festa,400,ATJ_LEVAR=maxi-shopping|ATJ_TESTE_SHOPPING=festa|ATJ_DIA=12-24")
  string(REPLACE "," ";" p ${t})
  list(GET p 0 nome)
  list(GET p 1 seg)
  list(GET p 2 var)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-${nome})
  string(REPLACE "|" ";" var "${var}")
  add_test(NAME bairro_${nome} COMMAND atj --teste-mapa ${seg} ${CMAKE_BINARY_DIR}/teste-${nome})
  set_tests_properties(bairro_${nome} PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_HORA=12;ATJ_QUALIDADE=2;ATJ_TELA=320x180;ATJ_SEM_DESENHO=1;${var}" TIMEOUT 600)
endforeach()
set_tests_properties(bairro_hud PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_HORA=12;ATJ_QUALIDADE=0;ATJ_TELA=640x360;ATJ_HUD=1") # este confere o desenho: não pode rodar sem ele
# a fofoca: 1000 partidas só na lógica (solução única) e o caso jogado inteiro no mapa real até os dois finais
add_test(NAME fofoca_logica COMMAND atj --teste-fofoca)
add_test(NAME dados_pedreira COMMAND atj --teste-pedreira)
add_test(NAME dados_shopping COMMAND atj --teste-shopping)
add_test(NAME dados_cinema COMMAND atj --teste-cinema)
add_test(NAME dados_peoes COMMAND atj --teste-peoes)
add_test(NAME dados_semente COMMAND atj --teste-semente)
add_test(NAME bairro_mundo COMMAND atj --teste-mundo) # blocos do mapa real montados em mundos diferentes: ruas, prédios e relevo iguais
set_tests_properties(bairro_mundo PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa" TIMEOUT 300)
# cidades de viagem: a conta da receita (sem janela; sem o id, confere todas) e Porto Alegre percorrida no jogo; o hospital e a polícia são os de lá
add_test(NAME viagem_receitas COMMAND atj --teste-viagem porto-alegre)
foreach(t "porto-alegre,900,ATJ_VIAGEM_TESTE=1" "porto-alegre-hospital,400,ATJ_HOSPITAL=1")
  string(REPLACE "," ";" p ${t})
  list(GET p 0 nome)
  list(GET p 1 seg)
  list(GET p 2 var)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-viagem-${nome})
  add_test(NAME viagem_${nome} COMMAND atj --teste-mapa ${seg} ${CMAKE_BINARY_DIR}/teste-viagem-${nome})
  set_tests_properties(viagem_${nome} PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_CIDADE=porto-alegre;ATJ_HORA=12;ATJ_QUALIDADE=2;ATJ_TELA=640x360;ATJ_SEM_DESENHO=1;${var}" TIMEOUT 600)
endforeach()
# a viagem inteira a partir de Jundiaí: balcão, raio-X, embarque, voo com a cidade sendo criada, volta grátis e a segunda viagem paga
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-viagem-passagem)
add_test(NAME viagem_passagem COMMAND atj --teste-mapa 900 ${CMAKE_BINARY_DIR}/teste-viagem-passagem)
set_tests_properties(viagem_passagem PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_PASSAGEM_TESTE=porto-alegre;ATJ_HORA=12;ATJ_QUALIDADE=2;ATJ_TELA=640x360;ATJ_SEM_DESENHO=1" TIMEOUT 600)
foreach(final bom ruim)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-caso-${final})
  add_test(NAME caso_${final} COMMAND atj --teste-mapa 1800 ${CMAKE_BINARY_DIR}/teste-caso-${final})
  set_tests_properties(caso_${final} PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_HORA=9;ATJ_QUALIDADE=1;ATJ_TELA=960x540;ATJ_SEM_DESENHO=1;ATJ_FOFOCA=1;ATJ_TESTE_CASO=${final}" TIMEOUT 600)
endforeach()
# corrida, fuga e comboio têm de FALHAR quando o jogador não reage (os carros que perseguem chegam mesmo até ele)
foreach(parte "16,16" "22,23" "36,36" "47,47")
  string(REPLACE "," "-" nome ${parte})
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-sem-defesa-${nome})
  add_test(NAME missoes_sem_defesa_${nome} COMMAND atj --teste-missoes 900 ${CMAKE_BINARY_DIR}/teste-sem-defesa-${nome})
  set_tests_properties(missoes_sem_defesa_${nome} PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_MISSOES_DE=${parte};ATJ_SEM_DEFESA=1;ATJ_LEVE=1;ATJ_TELA=640x360;ATJ_SEM_DESENHO=1" TIMEOUT 900)
endforeach()
# as 50 missões do começo ao fim no mapa real (atalhos de teleporte), sem alocação no laço; em 16 partes para rodarem juntas
foreach(parte "1,4" "5,8" "9,12" "13,16" "17,19" "20,22" "23,25" "26,28" "29,31" "32,34" "35,36" "37,38" "39,41" "42,44" "45,47" "48,50")
  string(REPLACE "," "-" nome ${parte})
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/teste-missoes-${nome})
  add_test(NAME missoes_${nome} COMMAND atj --teste-missoes 900 ${CMAKE_BINARY_DIR}/teste-missoes-${nome})
  set_tests_properties(missoes_${nome} PROPERTIES ENVIRONMENT "ATJ_CACHE=${CMAKE_BINARY_DIR}/cache-mapa;ATJ_MISSOES_DE=${parte};ATJ_LEVE=1;ATJ_SOMBRA=0;ATJ_TELA=640x360;ATJ_DESENHA_CADA=8" TIMEOUT 1800)
endforeach()
endif()
