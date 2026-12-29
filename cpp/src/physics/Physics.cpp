#include "physics/Physics.hpp"
#include "platform/Memoria.hpp"
#include <cstdlib>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <thread>

using namespace JPH;

Physics::Physics() {
  if (!Allocate) RegisterDefaultAllocator(); // o jogo já instalou o pool (core/AllocCounter) antes
  Factory::sInstance = new Factory();
  RegisterTypes();
  tempAlloc = std::make_unique<TempAllocatorImpl>(16 * 1024 * 1024);
#if defined(__EMSCRIPTEN__)
  const int threads = Memoria::economia() ? 1 : 2; // navegador: cada thread é um Web Worker do pool fixo (ver CMakeLists, PTHREAD_POOL_SIZE)
#else
  const int threads = std::getenv("ATJ_SEM_DESENHO") ? 0 : std::max(1, int(std::thread::hardware_concurrency()) - 1); // testes de comportamento: vários rodam ao mesmo tempo, e acordar threads custava mais que a conta
#endif
  jobs = std::make_unique<JobSystemThreadPool>(cMaxPhysicsJobs, cMaxPhysicsBarriers, threads);

  // uma camada de broadphase por camada de objeto; estático não colide com estático
  bpLayers = std::make_unique<BroadPhaseLayerInterfaceTable>(Layer::COUNT, 2);
  bpLayers->MapObjectToBroadPhaseLayer(Layer::STATIC, BroadPhaseLayer(0));
  bpLayers->MapObjectToBroadPhaseLayer(Layer::MOVING, BroadPhaseLayer(1));
  bpLayers->MapObjectToBroadPhaseLayer(Layer::SOLTO, BroadPhaseLayer(1));
  bpLayers->MapObjectToBroadPhaseLayer(Layer::OBJETO, BroadPhaseLayer(1));
  bpLayers->MapObjectToBroadPhaseLayer(Layer::SALA, BroadPhaseLayer(0));
  pairFilter = std::make_unique<ObjectLayerPairFilterTable>(Layer::COUNT);
  pairFilter->EnableCollision(Layer::MOVING, Layer::STATIC);
  pairFilter->EnableCollision(Layer::MOVING, Layer::MOVING);
  pairFilter->EnableCollision(Layer::SOLTO, Layer::STATIC);
  for (JPH::ObjectLayer c : {Layer::STATIC, Layer::MOVING, Layer::SOLTO, Layer::OBJETO}) pairFilter->EnableCollision(Layer::OBJETO, c);
  objVsBp = std::make_unique<ObjectVsBroadPhaseLayerFilterTable>(*bpLayers, 2, *pairFilter, Layer::COUNT);

  sys.Init(/*bodies*/ 8192, /*mutexes*/ 0, /*pares*/ 8192, /*contatos*/ 4096, *bpLayers, *objVsBp, *pairFilter);
  sys.SetGravity(Vec3(0, -9.81f, 0));
}

Physics::~Physics() {
  UnregisterTypes();
  delete Factory::sInstance;
  Factory::sInstance = nullptr;
}

BodyID Physics::addStaticBox(Vec3 he, RVec3 c, bool chao) {
  BodyCreationSettings s(new BoxShape(he), c, Quat::sIdentity(), EMotionType::Static, Layer::STATIC);
  if (chao) s.mFriction = ATRITO_CHAO;
  return bodies().CreateAndAddBody(s, EActivation::DontActivate);
}

BodyID Physics::addStaticBox(Vec3 he, RVec3 c, float yaw) {
  BodyCreationSettings s(new BoxShape(he), c, Quat::sRotation(Vec3::sAxisY(), yaw), EMotionType::Static, Layer::STATIC);
  return bodies().CreateAndAddBody(s, EActivation::DontActivate);
}

void Physics::step(float dt) { sys.Update(dt, 2, tempAlloc.get(), jobs.get()); }
