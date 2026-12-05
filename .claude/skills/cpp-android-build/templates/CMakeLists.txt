# Template: biblioteca C++ multiplataforma (Windows Release /O2 ↔ Android NDK com LTO, símbolos ocultos e strip).
# Troque "minhalib" e a lista de fontes. Configure com:
#   Windows: cmake -S . -B build/win -G Ninja -DCMAKE_BUILD_TYPE=Release
#   Android: cmake -S . -B build/android/arm64-v8a -G Ninja -DCMAKE_BUILD_TYPE=Release \
#              -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake \
#              -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_static
cmake_minimum_required(VERSION 3.22)
project(minhalib LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Seções separadas por função/dado em TUDO (também nas dependências) para o --gc-sections conseguir cortar.
if(ANDROID)
  string(APPEND CMAKE_C_FLAGS_RELEASE   " -O3 -ffunction-sections -fdata-sections")
  string(APPEND CMAKE_CXX_FLAGS_RELEASE " -O3 -ffunction-sections -fdata-sections")
endif()

add_library(minhalib SHARED
  src/minhalib.cpp
)
target_include_directories(minhalib PUBLIC include)

# Símbolos ocultos por padrão (igual a uma DLL no Windows); exporte só o que for API com API_EXPORT.
set_target_properties(minhalib PROPERTIES
  CXX_VISIBILITY_PRESET hidden
  C_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON)

# LTO em Release (MSVC: /GL + /LTCG; Clang do NDK: -flto)
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_ok OUTPUT ipo_msg LANGUAGES CXX)
if(ipo_ok)
  set_property(TARGET minhalib PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
else()
  message(STATUS "LTO indisponível: ${ipo_msg}")
endif()

if(MSVC)
  target_compile_options(minhalib PRIVATE "$<$<CONFIG:Release>:/O2;/Oi;/Gy>")
  target_link_options(minhalib PRIVATE "$<$<CONFIG:Release>:/OPT:REF;/OPT:ICF>")
elseif(ANDROID)
  # código morto fora, sem tabela de símbolos nem debug; ELF compatível com páginas de 16 KB (Android 15+)
  target_link_options(minhalib PRIVATE
    $<$<CONFIG:Release>:-Wl,--gc-sections> $<$<CONFIG:Release>:-Wl,--strip-all>
    -Wl,-z,max-page-size=16384)
endif()
