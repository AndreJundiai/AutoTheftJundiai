#include "render/ModeloGltf.hpp"

#include <nlohmann/json.hpp>
#include <rlgl.h>

#include <string>

namespace ModeloGltf {

namespace {
/** Pasta do arquivo SEM o "./" que o GetDirectoryPath do raylib põe na frente de caminhos relativos. */
std::string pastaDe(const char *caminho) {
  const std::string s(caminho);
  const size_t barra = s.find_last_of("/\\");
  return barra == std::string::npos ? std::string() : s.substr(0, barra + 1);
}
} // namespace

Model carregar(const char *caminho) {
  Model m = LoadModel(caminho);
  if (m.meshCount == 0) return m;

  // Faltou alguma textura? (no PC o raylib acha; no Android não)
  bool falta = false;
  for (int i = 1; i < m.materialCount; ++i)
    if (m.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture.id == rlGetTextureIdDefault()) falta = true;
  if (!falta) return m;

  // Lê o .gltf (texto) para achar a imagem base de cada material: material → textura → imagem → uri.
  char *texto = LoadFileText(caminho);
  if (!texto) return m;
  const nlohmann::json j = nlohmann::json::parse(texto, nullptr, false);
  UnloadFileText(texto);
  if (j.is_discarded()) return m;
  const auto &mats = j.value("materials", nlohmann::json::array());
  const auto &texs = j.value("textures", nlohmann::json::array());
  const auto &imgs = j.value("images", nlohmann::json::array());
  const std::string pasta = pastaDe(caminho);

  // No raylib, materials[0] é o material padrão e o material i do glTF fica em materials[i + 1].
  for (int i = 1; i < m.materialCount && size_t(i - 1) < mats.size(); ++i) {
    Texture2D &t = m.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture;
    if (t.id != rlGetTextureIdDefault()) continue;
    const auto &pbr = mats[i - 1].value("pbrMetallicRoughness", nlohmann::json::object());
    if (!pbr.contains("baseColorTexture")) continue;
    const int ti = pbr["baseColorTexture"].value("index", -1);
    if (ti < 0 || size_t(ti) >= texs.size()) continue;
    const int ii = texs[ti].value("source", -1);
    if (ii < 0 || size_t(ii) >= imgs.size() || !imgs[ii].contains("uri")) continue;
    const std::string arq = pasta + imgs[ii]["uri"].get<std::string>();
    Image im = LoadImage(arq.c_str());
    if (im.data == nullptr) {
      TraceLog(LOG_WARNING, "ATJ: textura do modelo nao abriu: %s", arq.c_str());
      continue;
    }
    t = LoadTextureFromImage(im);
    UnloadImage(im);
    TraceLog(LOG_INFO, "ATJ: textura do modelo carregada pelo caminho do APK: %s (%dx%d)", arq.c_str(), t.width, t.height);
  }
  return m;
}

} // namespace ModeloGltf
