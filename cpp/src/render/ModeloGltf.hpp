#pragma once
/**
 * Carregamento de modelo glTF com textura externa que funciona também no Android.
 *
 * O raylib monta o caminho da textura com GetDirectoryPath(), que põe "./" na frente de caminho relativo
 * ("./models/nathan/textures/...jpeg"). No Android o arquivo está dentro do APK e o AAssetManager não aceita
 * "./": a textura não abre e o personagem fica BRANCO (material sem textura). Aqui, se algum material ficou
 * sem textura, ela é lida de novo pelo caminho certo (sem "./"). No PC não muda nada (a textura já abriu).
 * Usado só no carregamento, nunca no laço.
 */
#include <raylib.h>

namespace ModeloGltf {
/** LoadModel() + conserto das texturas externas que não abriram. */
Model carregar(const char *caminho);
}
