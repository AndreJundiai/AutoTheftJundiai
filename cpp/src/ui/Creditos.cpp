#include "ui/Creditos.hpp"
#include "core/Controle.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
constexpr float TOPO = 58.f;
constexpr const char *ABAS[] = {"CRÉDITOS", "LICENÇAS DE TERCEIROS", "PRIVACIDADE"}, *ARQ[] = {"creditos.txt", "licencas.txt", "privacidade.txt"};
constexpr float TAM[] = {14.f, 24.f, 17.f, 14.f}; // por tipo de linha
}

void Creditos::abrir(const std::string &pasta) {
  for (std::size_t i = 0; i < textos_.size(); ++i) if (textos_[i].empty()) if (char *t = LoadFileText((pasta + ARQ[i]).c_str())) { textos_[i] = t; UnloadFileText(t); }
  irPara(0);
}

void Creditos::quebrar(const Hud::Fontes &f, float larg) {
  linhas_.clear(); largura_ = larg; float y = 0; std::istringstream e(textos_[std::size_t(pagina_)]); std::string l;
  while (std::getline(e, l)) {
    if (!l.empty() && l.back() == '\r') l.pop_back();
    Tipo t = TEXTO; std::string url;
    if (l.rfind("## ", 0) == 0) { t = SECAO; l.erase(0, 3); y += 10.f; }
    else if (l.rfind("# ", 0) == 0) { t = TITULO; l.erase(0, 2); }
    else if (l.rfind("> ", 0) == 0) { t = LINK; const std::size_t b = l.find(" | "); url = l.substr(2, b == std::string::npos ? b : b - 2); l = b == std::string::npos ? url : l.substr(b + 3); }
    const Font &fo = t == TEXTO ? f.reg : f.bold; const float tam = TAM[t], passo = tam * 1.42f;
    if (l.empty()) { y += 8.f; continue; }
    std::string atual; std::istringstream w(l); std::string p; // palavra por palavra
    while (w >> p) {
      const std::string junto = atual.empty() ? p : atual + ' ' + p;
      if (!atual.empty() && Hud::largura(fo, junto.c_str(), tam) > larg) { linhas_.push_back({t, atual, url, y}); y += passo; atual = p; } else atual = junto;
    }
    if (!atual.empty()) { linhas_.push_back({t, atual, url, y}); y += passo; }
    if (t == TITULO) y += 6.f;
  }
  altura_ = y + 30.f;
}

bool Creditos::quadro(const Hud::Fontes &f, float W, float H, float esc) {
  const float larg = std::min(W - 48.f, 820.f), x = (W - larg) * 0.5f, cabe = H - TOPO - 8.f;
  if (std::fabs(largura_ - larg) > 0.5f) quebrar(f, larg);
  const Vector2 m{GetMousePosition().x / esc, GetMousePosition().y / esc}; const ComandoMenu c = Controle::menu();
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) andou_ = 0;
  if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && m.y > TOPO) { const float d = GetMouseDelta().y / esc; rola_ -= d; andou_ += std::fabs(d); }
  rola_ -= GetMouseWheelMove() * 60.f; rola_ += float(c.passo) * 60.f; if (IsKeyPressed(KEY_PAGE_DOWN)) rola_ += cabe * 0.9f; if (IsKeyPressed(KEY_PAGE_UP)) rola_ -= cabe * 0.9f;
  rola_ = std::clamp(rola_, 0.f, std::max(0.f, altura_ - cabe));
  const bool solto = IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && andou_ < 8.f; const char *abrir = nullptr;

  DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{8, 10, 20, 236});
  for (const Linha &l : linhas_) {
    const float y = TOPO + 8.f + l.y - rola_; if (y < TOPO - 30.f) continue; if (y > H) break;
    const float tam = TAM[l.tipo]; const Color cor = l.tipo == TEXTO ? Color{225, 228, 235, 255} : l.tipo == LINK ? Color{120, 200, 255, 255} : Color{255, 212, 0, 255};
    Hud::texto(l.tipo == TEXTO ? f.reg : f.bold, l.texto.c_str(), x, y, tam, cor, false);
    if (l.tipo == LINK && solto && m.y > TOPO && CheckCollisionPointRec(m, {x, y - 5.f, larg, tam + 11.f})) abrir = l.url.c_str();
  }
  if (altura_ > cabe) { const float h = std::max(24.f, cabe * cabe / altura_); DrawRectangleRounded({W - 9.f, TOPO + 4.f + (cabe - h) * rola_ / (altura_ - cabe), 4.f, h}, 1.f, 4, Color{255, 255, 255, 110}); }

  DrawRectangle(0, 0, int(W) + 1, int(TOPO), Color{8, 10, 20, 255}); bool volta = c.voltar || c.ok || IsKeyPressed(KEY_BACKSPACE);
  float bx = W - 12.f; int nova = -1;
  for (int i = 3; i >= 0; --i) { // VOLTAR à esquerda; as abas à direita
    const char *rot = i == 3 ? "VOLTAR" : ABAS[i]; const float tam = W < 760.f ? 12.f : 15.f, w = Hud::largura(f.bold, rot, tam) + 24.f; Rectangle r{12.f, 10.f, w, 38.f}; if (i < 3) { bx -= w; r.x = bx; bx -= 8.f; }
    const bool sel = i == pagina_; DrawRectangleRounded(r, 0.3f, 6, sel ? Color{255, 212, 0, 255} : Color{255, 255, 255, 30}); Hud::texto(f.bold, rot, r.x + 12.f, r.y + (38.f - tam) * 0.5f, tam, sel ? Color{17, 17, 17, 255} : RAYWHITE, false);
    if (solto && CheckCollisionPointRec(m, r)) { if (i == 3) volta = true; else nova = i; }
  }
  if (nova >= 0) irPara(nova);
  if (abrir) OpenURL(abrir);
  return !volta;
}
