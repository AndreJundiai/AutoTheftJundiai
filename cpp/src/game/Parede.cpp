#include "game/Parede.hpp"
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <cmath>

bool Parede::raio(const Physics &p, Vector3 de, float dx, float dz, float ate, Vector3 &em, Vector3 &n) {
  const JPH::RRayCast r(JPH::RVec3(de.x, de.y, de.z), JPH::Vec3(dx * ate, 0, dz * ate)); JPH::RayCastResult h;
  if (!p.sys.GetNarrowPhaseQuery().CastRay(r, h, {}, JPH::SpecifiedObjectLayerFilter(Layer::STATIC))) return false;
  const JPH::RVec3 q = r.GetPointOnRay(h.mFraction); JPH::BodyLockRead trava(p.sys.GetBodyLockInterface(), h.mBodyID); if (!trava.Succeeded()) return false;
  const JPH::Vec3 m = trava.GetBody().GetWorldSpaceSurfaceNormal(h.mSubShapeID2, q); em = {float(q.GetX()), float(q.GetY()), float(q.GetZ())}; n = {m.GetX(), m.GetY(), m.GetZ()};
  if (n.x * dx + n.z * dz > 0) n = {-n.x, -n.y, -n.z};
  return std::fabs(n.y) < 0.15f;
}

Parede::Lugar Parede::tentar(float x, float z, int n, float meia, const Streamer &mapa, const RoadGraph &g, const Physics &phys) {
  const float ta = float(n) * 2.4f, tr = 6.f * std::sqrt(float(n)); float cx, cz, rumo; Lugar l;
  if (!g.naCalcada(x + std::sin(ta) * tr, z + std::cos(ta) * tr, 70.f, cx, cz, rumo) || !mapa.ready(cx, cz)) return l;
  const float y = mapa.height(cx, cz), dx = -std::sin(rumo), dz = -std::cos(rumo); Vector3 q, m, e1, n1; if (!raio(phys, {cx, y + 1.2f, cz}, dx, dz, 13.f, q, m)) return l;
  for (const float s : {-meia, meia}) if (!raio(phys, {cx + dz * s, y + 1.9f, cz - dx * s}, dx, dz, 14.f, e1, n1) || std::hypot(e1.x - q.x, e1.z - q.z) > meia * 1.12f + 0.45f || n1.x * m.x + n1.z * m.z < 0.94f) return l;
  const float yq = mapa.height(q.x + m.x * 0.5f, q.z + m.z * 0.5f); if (std::fabs(yq - y) > 1.2f) return l;
  bool livre = true; mapa.forEachInterior([&](const InteriorInfo &in) { livre = livre && std::hypot(in.portaX - q.x, in.portaZ - q.z) > 4.f + meia; }); if (!livre) return l;
  return {q.x, yq, q.z, std::atan2(m.x, m.z), std::hypot(q.x - cx, q.z - cz), true};
}

Parede::Lugar Parede::insistir(float x, float z, int &n, float meia, const Streamer &mapa, const RoadGraph &g, const Physics &phys) {
  const int vez = n++; Lugar q = tentar(x, z, vez, vez < 30 ? meia : 1.6f, mapa, g, phys);
  if (!q.ok && n > 60) { float cx, cz, r; if (g.naCalcada(x, z, 90.f, cx, cz, r)) q = {cx, mapa.height(cx, cz), cz, r, 1.f, true}; }
  return q;
}
