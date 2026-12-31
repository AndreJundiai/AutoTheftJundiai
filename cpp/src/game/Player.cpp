#include "game/Player.hpp"
#include "physics/FiltroSala.hpp"
#include "game/Salas.hpp"
#include "render/Acessorios.hpp"
#include "render/ModeloGltf.hpp"
#include "render/Multidao.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

// raylib 6 renomeou campos da animação e aceita quadro fracionado (interpolado)
#if RAYLIB_VERSION_MAJOR >= 6
#define ANIM_FRAMES(a) ((a).keyframeCount)
#define MODEL_BONES(m) ((m).skeleton.boneCount)
#define ANIM_FRAME_ARG(f) (f)
#else
#define ANIM_FRAMES(a) ((a).frameCount)
#define MODEL_BONES(m) ((m).boneCount)
#define ANIM_FRAME_ARG(f) int(f)
#endif

// só os nomes do Jolt usados aqui (o Jolt também tem Color/Matrix, que colidem com os do raylib)
using JPH::Vec3;
using JPH::RVec3;
using JPH::Quat;
using JPH::Plane;
using JPH::CapsuleShape;
using JPH::RotatedTranslatedShapeSettings;
using JPH::CharacterVirtual;
using JPH::CharacterVirtualSettings;
using JPH::DegreesToRadians;

static constexpr float H = 1.78f, R = 0.3f; // altura e raio do jogador (m)

void Player::create(Physics &phys, RVec3 pos) {
  CharacterVirtualSettings s;
  const float half = 0.5f * (H - 2 * R);
  s.mShape = RotatedTranslatedShapeSettings(Vec3(0, half + R, 0), Quat::sIdentity(), new CapsuleShape(half, R)).Create().Get();
  s.mMaxSlopeAngle = DegreesToRadians(50.f);
  s.mMaxStrength = 230.f; // N: arrasta um caixote de 25 kg; tambor cheio e carro continuam parados
  s.mSupportingVolume = Plane(Vec3::sAxisY(), -R);
  ch = new CharacterVirtual(&s, pos, Quat::sIdentity(), 0, &phys.sys);
  antes = visivel = {float(pos.GetX()), float(pos.GetY()), float(pos.GetZ())}; topo = antes.y; // sem isto, começar abaixo da altura 0 contava como queda
}

void Player::ligar(Multidao *m) { md = m; tipo = m ? m->indice("andre") : -1; if (tipo < 0) md = nullptr; }

void Player::carregarNathan(const char *path, const Shader &sh) {
  model = ModeloGltf::carregar(path); // textura certa também no Android (ver ModeloGltf.hpp)
  anims = LoadModelAnimations(path, &animCount);
  for (int i = 0; i < model.materialCount; ++i) model.materials[i].shader = sh;
  // normaliza para 1,78 m com os pés em y = 0 (o glTF pode vir em cm e/ou com Z para cima)
  const BoundingBox bb = GetModelBoundingBox(model);
  const Vector3 ext = Vector3Subtract(bb.max, bb.min);
  yUp = ext.y >= ext.z;
  const float tall = yUp ? ext.y : ext.z;
  scale = tall > 0 ? H / tall : 1.f;
  feet = -(yUp ? bb.min.y : bb.min.z) * scale;
  TraceLog(LOG_INFO, "RJ: Nathan %s, altura do modelo %.2f, escala %.4f, animacoes %d, ossos do modelo %d, malhas %d", yUp ? "Y-up" : "Z-up", tall, scale, animCount, MODEL_BONES(model), model.meshCount);
  for (int i = 0; i < animCount; ++i) TraceLog(LOG_INFO, "RJ: animacao %d '%s': %d quadros, %d ossos", i, anims[i].name, ANIM_FRAMES(anims[i]), int(anims[i].boneCount));
  for (int i = 0; i < model.meshCount; ++i) TraceLog(LOG_INFO, "RJ: malha %d: %d vertices, pesos %s, animVertices %s", i, model.meshes[i].vertexCount, model.meshes[i].boneWeights ? "sim" : "nao", model.meshes[i].animVertices ? "sim" : "nao");
}

// por golpe (Player::Golpe): duração em s e fração em que ele chega
static constexpr float DUR_GOLPE[5] = {0, 0.42f, 0.42f, 0.62f, 0.55f}, CHEGA[5] = {0, 0.60f, 0.32f, 0.45f, 0.40f};
int Player::golpeAtual(float de, float ate) const { if (lutando <= 0) return 0; const float f = 1.f - lutando / DUR_GOLPE[golpe]; return f >= de && f <= ate ? golpe : 0; }
static Vector3 rl(RVec3 p) { return {float(p.GetX()), float(p.GetY()), float(p.GetZ())}; }
void Player::teleport(RVec3 pos) { ch->SetPosition(pos); ch->SetLinearVelocity(Vec3::sZero()); vx = vz = 0; antes = visivel = rl(pos); topo = float(pos.GetY()); queda = 0; }

void Player::contatos(const Physics &phys) const {
  const RVec3 o = ch->GetPosition(); const Vec3 v = ch->GetLinearVelocity(); std::printf("    y %.2f, vel %.2f %.2f %.2f, vx %.2f vz %.2f\n", double(o.GetY()), double(v.GetX()), double(v.GetY()), double(v.GetZ()), double(vx), double(vz));
  for (const auto &c : ch->GetActiveContacts()) { const JPH::BodyID b = c.mBodyB; const RVec3 q = phys.sys.GetBodyInterface().GetPosition(b); const Vec3 lv = phys.sys.GetBodyInterface().GetLinearVelocity(b);
    std::printf("    encosta: corpo %u (%.1f, %.1f, %.1f) vel %.1f, movimento %d, camada %d, normal %.2f %.2f %.2f, dist %.3f\n", b.GetIndex(), double(q.GetX()), double(q.GetY()), double(q.GetZ()), double(lv.Length()), int(phys.sys.GetBodyInterface().GetMotionType(b)), int(phys.sys.GetBodyInterface().GetObjectLayer(b)), double(c.mContactNormal.GetX()), double(c.mContactNormal.GetY()), double(c.mContactNormal.GetZ()), double(c.mDistance)); }
}

void Player::suavizar(float k) { visivel = Vector3Lerp(antes, rl(ch->GetPosition()), k); }

void Player::updateFoot(Physics &phys, const FootInput &in, float dt) {
  const AjustePe &a = ajuste;
  antes = rl(ch->GetPosition());
  // velocidade pedida: direção × curva do empurrão (correr ignora a deflexão, como no JS)
  const float m = std::min(1.f, std::sqrt(in.mx * in.mx + in.mz * in.mz));
  float alvo = 0;
  const bool nada = nadando();
  if (agua > 0.4f) { abaixado = false; if (nada) lutando = 0, proximo = 0; }
  else if (in.agachar) abaixado = !abaixado;
  if (in.pular || (in.run && m > 0.5f)) abaixado = false;
  folgaCombo -= dt;
  if (lutando > 0) { // o golpe chega na conta da física: não depende de quantos quadros a tela desenha
    const float dur = DUR_GOLPE[golpe], f0 = 1.f - lutando / dur, f1 = f0 + dt / dur;
    if (f0 < CHEGA[golpe] && f1 >= CHEGA[golpe]) impacto = golpe;
    lutando -= dt;
  }
  if (in.golpe && !nada) proximo = in.golpe;
  if (proximo && lutando <= 0 && noAr == 0) {
    golpe = proximo; proximo = 0; abaixado = false;
    if (golpe == SOCO) { combo = folgaCombo > 0 ? (combo + 1) % 3 : 0; golpe = combo == 0 ? SOCO : combo == 1 ? SOCO2 : CHUTE; }
    lutando = DUR_GOLPE[golpe]; folgaCombo = lutando + 0.6f;
  }
  costas = in.deCostas && m > 1e-3f;
  correndo = in.run && m > 0.5f && !costas && speed > a.andar ? correndo + dt : 0.f;
  if (m > 1e-3f) alvo = costas ? a.costas : in.run ? (correndo > a.folego ? a.disparada : a.correr) : a.andarMin + (a.andar - a.andarMin) * m;
  if (abaixado) alvo = std::min(alvo, a.agachado);
  { // água: rasa, pesa nas pernas; funda, é nado
    const bool forte = nada && in.run && m > 0.5f && !semFolego;
    cansa = std::clamp(cansa + dt * (forte ? 1.f / a.folegoNado : -1.f / 6.f), 0.f, 1.f); if (cansa >= 1.f) semFolego = true; else if (cansa < 0.35f) semFolego = false;
    if (nada) { alvo = m > 1e-3f ? (forte ? a.nadarForte : a.nadar * (0.45f + 0.55f * m)) : 0.f; correndo = 0; costas = false; }
    else if (agua > 0) alvo = std::min(alvo * (1.f - 0.55f * agua / 1.05f), a.correr);
  }
  alvo *= turbo; if (lutando > 0) alvo = 0; // plantado enquanto bate
  const float dx = m > 1e-3f ? in.mx / m : 0.f, dz = m > 1e-3f ? in.mz / m : 0.f;
  const float wx = dx * alvo, wz = dz * alvo;
  // rampa linear até a velocidade pedida: acelera na mesma direção, freia (mais forte) para parar ou virar
  const float ex = wx - vx, ez = wz - vz, el = std::sqrt(ex * ex + ez * ez);
  if (el > 1e-5f) {
    const bool ganhando = (wx * vx + wz * vz) >= (vx * vx + vz * vz) - 1e-4f; // só cresce na direção atual
    const float passo = (ganhando ? a.acelerar : a.frear) * dt * (noAr > a.tolerancia ? a.noAr : nada ? 0.16f : 1.f); // na água ele desliza
    if (el <= passo) { vx = wx; vz = wz; }
    else { vx += ex * (passo / el); vz += ez * (passo / el); }
  }
  float saiX = 0, saiZ = 0;
  if (md && !nada) { // gente tem corpo: escorrega em volta dela; se fecharam a passagem, depois de um instante pede licença e passa de lado
    const Vector3 eu = rl(ch->GetPosition()); const float raio = espreme > 1.2f ? a.gente * 0.5f : a.gente; bool preso = false;
    for (int i = 0; i < md->nFirme; ++i) {
      const float px = eu.x - md->firme[std::size_t(i)].x, pz = eu.z - md->firme[std::size_t(i)].z, d = std::sqrt(px * px + pz * pz); if (d >= raio || d < 1e-3f) continue;
      const float nx = px / d, nz = pz / d, contra = vx * nx + vz * nz, sai = std::min(1.8f, (raio - d) * 9.f);
      if (contra < 0) { vx -= nx * contra; vz -= nz * contra; } preso |= m > 0.3f && dx * nx + dz * nz < -0.4f;
      saiX += nx * sai; saiZ += nz * sai; ++encostado;
    }
    espreme = preso ? std::min(espreme + dt, 2.2f) : std::max(0.f, espreme - dt);
  }
  Vec3 v(vx + esteira.x + saiX, ch->GetLinearVelocity().GetY(), vz + esteira.z + saiZ);
  const bool apoiado = ch->GetGroundState() == CharacterVirtual::EGroundState::OnGround;
  const float y = float(ch->GetPosition().GetY());
  pousando = std::max(0.f, pousando - dt);
  pediuPulo = in.pular && agua < 0.6f ? a.memoria : pediuPulo - dt;
  if (apoiado && !(pulou && noAr < 0.1f)) { // chão: o tombo só pede "pouso" se foi alto
    if (noAr > 0.12f && vyMin < -2.6f) pousando = std::clamp(-vyMin * 0.075f, 0.25f, 0.45f);
    if (agua > 0.5f) pousando = 0; // a água amortece a queda
    else if (noAr > 0) queda = topo - y;
    noAr = 0; vyMin = 0; pulou = false; topo = y;
  } else { noAr += dt; topo = std::max(topo, y); }
  if (pediuPulo > 0 && !pulou && noAr <= a.tolerancia && pousando <= 0.36f) { v.SetY(a.pulo); pulou = true; noAr = 0.001f; pediuPulo = pousando = 0; }
  else if (apoiado && !pulou) v.SetY(0);
  else v.SetY(v.GetY() - a.gravidade * dt);
  ch->SetLinearVelocity(v);
  // nas salas (embaixo da cidade) só o que é fixo segura o jogador: carro ou peça que caia do mapa até lá não o arrasta
  static const struct SoFixo final : JPH::ObjectLayerFilter { bool ShouldCollide(JPH::ObjectLayer l) const override { return l == Layer::STATIC; } } soFixo;
  static const JPH::BodyFilter semFiltro;
  const JPH::DefaultObjectLayerFilter todos = phys.sys.GetDefaultLayerFilter(Layer::MOVING);
  ch->ExtendedUpdate(dt, Vec3(0, -a.gravidade, 0), upd, phys.sys.GetDefaultBroadPhaseLayerFilter(Layer::MOVING),
                     emSala ? static_cast<const JPH::ObjectLayerFilter &>(soFixo) : sala && sala->onde != FiltroSala::RUA ? static_cast<const JPH::ObjectLayerFilter &>(*sala) : static_cast<const JPH::ObjectLayerFilter &>(todos), sala ? static_cast<const JPH::BodyFilter &>(*sala) : semFiltro, {}, phys.temp());
  vyMin = std::min(vyMin, v.GetY());
  speed = std::sqrt(vx * vx + vz * vz);
  // rumo: segue o comando (resposta imediata); sem comando, a velocidade que sobrou
  float qx = dx, qz = dz;
  if (m <= 1e-3f) { if (speed <= a.paradoAbaixo) return; qx = vx; qz = vz; }
  float d = std::atan2(costas ? -qx : qx, costas ? -qz : qz) - heading;
  while (d > PI) d -= 2 * PI;
  while (d < -PI) d += 2 * PI;
  girou = d;
  heading += d * std::min(1.f, (nada ? 3.5f : a.giro) * dt);
}

/** Máquina de estados: escolhe o clipe pelo que o corpo está fazendo; a Multidao mistura a troca. */
void Player::animar(float dt) {
  const int antes = clipe;
  float alvoInc = 0; chute = empurra = -1.f;
  if (clipeForcado >= 0) { clipe = clipeForcado; fase = faseForcada; ocioso = 0; abaixado = false; impacto = proximo = 0; lutando = 0; return; }
  if (nadando() && noAr < 0.3f) { clipe = speed > ajuste.nadar + 0.35f ? Multidao::CORRER : speed > 0.3f ? Multidao::ANDAR : Multidao::PARADO; ocioso = 0; } // a pose do nado é da Multidao
  else if (noAr > (pulou ? 0.f : 0.14f)) { clipe = Multidao::CAIR; ocioso = 0; }
  else if (pousando > 0 && speed < 2.f) { clipe = Multidao::POUSAR; ocioso = 0; }
  else if (lutando > 0) {
    // o clipe LUTAR tem dois socos, que chegam em 0,30 e 0,66 (tools/blender/clipes.py): cada golpe usa a sua metade
    const float f0 = std::clamp(1.f - lutando / DUR_GOLPE[golpe], 0.f, 1.f); ocioso = 0; inclina = 0;
    clipe = golpe == EMPURRAO ? Multidao::PARADO : Multidao::LUTAR; fase = golpe == SOCO ? f0 * 0.5f : golpe == SOCO2 ? 0.5f + f0 * 0.499f : 0.02f;
    chute = golpe == CHUTE ? f0 : -1.f; empurra = golpe == EMPURRAO ? f0 : -1.f;
    return;
  }
  else if (abaixado) { clipe = speed > ajuste.paradoAbaixo ? Multidao::AGACHADO : Multidao::AGACHAR; ocioso = 0; }
  else if (speed > ajuste.paradoAbaixo) {
    ocioso = 0;
    constexpr float FOLGA = 0.4f; // para voltar ao clipe mais lento: não fica trocando no limite
    const bool dispara = speed > ajuste.galope - (clipe == Multidao::FUGIR ? FOLGA : 0.f);
    const bool corre = speed > ajuste.trote - (clipe == Multidao::CORRER || clipe == Multidao::FUGIR ? FOLGA : 0.f);
    clipe = costas ? Multidao::ANDAR : dispara ? Multidao::FUGIR : corre ? Multidao::CORRER : Multidao::ANDAR;
    alvoInc = agua > 0.3f ? 0.10f : speed > ajuste.correr + 0.4f ? 0.16f : 0.f;
  } else if (std::fabs(girou) > 0.6f) { clipe = Multidao::VIRAR; ocioso = 0; }
  else { // parado: respira e, de vez em quando, muda de apoio, olha em volta ou confere o celular
    ocioso += dt;
    const float ciclo = std::fmod(ocioso, 46.f);
    clipe = ciclo < 7.f ? Multidao::PARADO : ciclo < 17.f ? Multidao::ESPERA : ciclo < 22.f ? Multidao::OLHAR : ciclo < 30.f ? Multidao::PARADO : ciclo < 38.f ? Multidao::TELEFONE : Multidao::ESPERA;
  }
  girou *= std::max(0.f, 1.f - dt * 10.f);
  inclina += (alvoInc - inclina) * std::min(1.f, dt * 5.f);
  const auto c = Multidao::Clipe(clipe);
  const auto locomocao = [](int k) { return k == Multidao::ANDAR || k == Multidao::CORRER || k == Multidao::FUGIR || k == Multidao::AGACHADO; };
  if (antes != clipe && !(locomocao(antes) && locomocao(clipe))) fase = 0; // entre passos a fase continua: o mesmo pé no chão
  if (locomocao(clipe)) fase += (costas ? -1.f : 1.f) * dt * speed / md->passada(tipo, c);
  else fase += dt / Multidao::duracao(c);
  if (!Multidao::umaVez(c)) fase -= std::floor(fase);
}

void Player::desenharCabeca() const {
  if (!md || !acessorios) return;
  if (coroa) acessorios->naCabeca(*md, Acessorios::COROA, WHITE); else if (bone) acessorios->naCabeca(*md, Acessorios::BONE, corBone);
  if (oculos) acessorios->naCabeca(*md, Acessorios::OCULOS, WHITE);
}

void Player::draw(float dt) {
  if (md) {
    animar(dt); // mesmo invisível: o estado não fica velho
    if (!visible) return;
    const Vector3 p = position();
    md->comecar();
    if (solto) { md->desenharSolto(tipo, osso, {quadril.x, quadril.y + piso, quadril.z}, p.x, p.y + piso, p.z, heading, Multidao::ID_JOGADOR); md->fim(); desenharCabeca(); return; }
    if (lutando > 0 && empurra >= 0) { md->pega = Multidao::EMPURRA; inclina = 0.30f * std::sin(std::min(1.f, empurra * 1.6f) * PI); }
    if (lutando > 0) md->chute = chute;
    const float rc = clipeForcado >= 0 ? recuo : 0.f;
    if (float f = fase, sobe = 0; clipeForcado >= 0 && gestoForcado) { relogioGesto += dt; clipe = Salas::pose(gestoForcado, *md, 1, relogioGesto, f, sobe); fase = f; }
    md->estica = estica; md->largura = largo; md->desenhar(tipo, Multidao::Clipe(clipe), fase, p.x - std::sin(heading) * rc, p.y + (noAr > 0 ? piso * 0.5f : piso), p.z - std::cos(heading) * rc, heading, Multidao::ID_JOGADOR, inclina);
    md->fim(); desenharCabeca();
    return;
  }
  if (!visible) return;
  if (animCount > 0) {
    const ModelAnimation &a = anims[walkAnim];
    // passo acompanha a velocidade; parado = quadro neutro
    if (speed > ajuste.paradoAbaixo) animFrame += dt * 30.f * (speed / 1.4f);
    else animFrame = 2; // parado: quadro neutro logo depois da pose de montagem (o quadro 0 é de braços abertos)
    UpdateModelAnimation(model, a, ANIM_FRAME_ARG(std::fmod(animFrame, float(ANIM_FRAMES(a)))));
  }
  const Vector3 p = position();
  // modelo: (Z-up → Y-up) e gira para o rumo do jogador
  Matrix m = MatrixScale(scale, scale, scale);
  if (!yUp) m = MatrixMultiply(m, MatrixRotateX(-PI / 2));
  m = MatrixMultiply(m, MatrixRotateY(heading));
  m = MatrixMultiply(m, MatrixTranslate(p.x, p.y + feet + piso, p.z));
  model.transform = m;
  DrawModel(model, {0, 0, 0}, 1.f, WHITE);
}

void Player::unload() { if (!model.meshCount) return; if (anims) UnloadModelAnimations(anims, animCount); UnloadModel(model); }
