#include "game/Player.hpp"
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

  model = LoadModel(path);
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
  const float target = in.run ? 6.0f : 3.2f;
  // aceleração suave (não vai de 0 a 100% num quadro), como no jogo web
  const float k = std::min(1.f, 10.f * dt);
  vx += (in.mx * target - vx) * k;
  vz += (in.mz * target - vz) * k;
  Vec3 v(vx, ch->GetLinearVelocity().GetY(), vz);
  if (ch->GetGroundState() == CharacterVirtual::EGroundState::OnGround) v.SetY(0);
  else v.SetY(v.GetY() - 9.81f * dt);
  ch->SetLinearVelocity(v);
  ch->ExtendedUpdate(dt, Vec3(0, -9.81f, 0), upd, phys.sys.GetDefaultBroadPhaseLayerFilter(Layer::MOVING),
                     phys.sys.GetDefaultLayerFilter(Layer::MOVING), {}, {}, phys.temp());
  speed = std::sqrt(vx * vx + vz * vz);
  if (speed > 0.25f) heading = std::atan2(vx, vz);
}

void Player::draw(float dt) {
  if (!visible) return;
  if (animCount > 0) {
    const ModelAnimation &a = anims[walkAnim];
    // passo acompanha a velocidade; parado = quadro neutro
    if (speed > 0.2f) animFrame += dt * 30.f * (speed / 1.4f);
    else animFrame = 2; // parado: quadro neutro logo depois da pose de montagem (o quadro 0 é de braços abertos)
    UpdateModelAnimation(model, a, ANIM_FRAME_ARG(std::fmod(animFrame, float(ANIM_FRAMES(a)))));
  }
  const Vector3 p = position();
  // modelo: (Z-up → Y-up) e gira para o rumo do jogador
  Matrix m = MatrixScale(scale, scale, scale);
  if (!yUp) m = MatrixMultiply(m, MatrixRotateX(-PI / 2));
  m = MatrixMultiply(m, MatrixRotateY(heading));
  m = MatrixMultiply(m, MatrixTranslate(p.x, p.y + feet, p.z));
  model.transform = m;
  DrawModel(model, {0, 0, 0}, 1.f, WHITE);
}

void Player::unload() { if (anims) UnloadModelAnimations(anims, animCount); UnloadModel(model); }
