#include "game/Player.hpp"
#include "render/ModeloGltf.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <cmath>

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

void Player::create(Physics &phys, RVec3 pos, const char *path) {
  CharacterVirtualSettings s;
  const float half = 0.5f * (H - 2 * R);
  s.mShape = RotatedTranslatedShapeSettings(Vec3(0, half + R, 0), Quat::sIdentity(), new CapsuleShape(half, R)).Create().Get();
  s.mMaxSlopeAngle = DegreesToRadians(50.f);
  s.mSupportingVolume = Plane(Vec3::sAxisY(), -R);
  ch = new CharacterVirtual(&s, pos, Quat::sIdentity(), 0, &phys.sys);

  model = ModeloGltf::carregar(path); // textura certa também no Android (ver ModeloGltf.hpp)
  anims = LoadModelAnimations(path, &animCount);
  // normaliza para 1,78 m com os pés em y = 0 (o glTF pode vir em cm e/ou com Z para cima)
  const BoundingBox bb = GetModelBoundingBox(model);
  const Vector3 ext = Vector3Subtract(bb.max, bb.min);
  yUp = ext.y >= ext.z;
  const float tall = yUp ? ext.y : ext.z;
  scale = tall > 0 ? H / tall : 1.f;
  feet = -(yUp ? bb.min.y : bb.min.z) * scale;
  TraceLog(LOG_INFO, "ATJ: Nathan %s, altura do modelo %.2f, escala %.4f, animacoes %d, ossos do modelo %d, malhas %d", yUp ? "Y-up" : "Z-up", tall, scale, animCount, MODEL_BONES(model), model.meshCount);
  for (int i = 0; i < animCount; ++i) TraceLog(LOG_INFO, "ATJ: animacao %d '%s': %d quadros, %d ossos", i, anims[i].name, ANIM_FRAMES(anims[i]), int(anims[i].boneCount));
  for (int i = 0; i < model.meshCount; ++i) TraceLog(LOG_INFO, "ATJ: malha %d: %d vertices, pesos %s, animVertices %s", i, model.meshes[i].vertexCount, model.meshes[i].boneWeights ? "sim" : "nao", model.meshes[i].animVertices ? "sim" : "nao");
}

void Player::teleport(RVec3 pos) { ch->SetPosition(pos); ch->SetLinearVelocity(Vec3::sZero()); vx = vz = 0; }

Vector3 Player::position() const { RVec3 p = ch->GetPosition(); return {float(p.GetX()), float(p.GetY()), float(p.GetZ())}; }

void Player::updateFoot(Physics &phys, const FootInput &in, float dt) {
  const AjustePe &a = ajuste;
  // velocidade pedida: direção × curva do empurrão (correr ignora a deflexão, como no JS)
  const float m = std::min(1.f, std::sqrt(in.mx * in.mx + in.mz * in.mz));
  float alvo = 0;
  if (m > 1e-3f) alvo = in.run ? a.correr : a.andarMin + (a.andar - a.andarMin) * m;
  const float dx = m > 1e-3f ? in.mx / m : 0.f, dz = m > 1e-3f ? in.mz / m : 0.f;
  const float wx = dx * alvo, wz = dz * alvo;
  // rampa linear até a velocidade pedida: acelera na mesma direção, freia (mais forte) para parar ou virar
  const float ex = wx - vx, ez = wz - vz, el = std::sqrt(ex * ex + ez * ez);
  if (el > 1e-5f) {
    const bool ganhando = (wx * vx + wz * vz) >= (vx * vx + vz * vz) - 1e-4f; // só cresce na direção atual
    const float passo = (ganhando ? a.acelerar : a.frear) * dt;
    if (el <= passo) { vx = wx; vz = wz; }
    else { vx += ex * (passo / el); vz += ez * (passo / el); }
  }
  Vec3 v(vx, ch->GetLinearVelocity().GetY(), vz);
  if (ch->GetGroundState() == CharacterVirtual::EGroundState::OnGround) v.SetY(0);
  else v.SetY(v.GetY() - a.gravidade * dt);
  ch->SetLinearVelocity(v);
  ch->ExtendedUpdate(dt, Vec3(0, -a.gravidade, 0), upd, phys.sys.GetDefaultBroadPhaseLayerFilter(Layer::MOVING),
                     phys.sys.GetDefaultLayerFilter(Layer::MOVING), {}, {}, phys.temp());
  speed = std::sqrt(vx * vx + vz * vz);
  // rumo: segue o comando (resposta imediata); sem comando, a velocidade que sobrou
  float qx = dx, qz = dz;
  if (m <= 1e-3f) { if (speed <= a.paradoAbaixo) return; qx = vx; qz = vz; }
  float d = std::atan2(qx, qz) - heading;
  while (d > PI) d -= 2 * PI;
  while (d < -PI) d += 2 * PI;
  heading += d * std::min(1.f, a.giro * dt);
}

void Player::draw(float dt) {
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

void Player::unload() { if (anims) UnloadModelAnimations(anims, animCount); UnloadModel(model); }
