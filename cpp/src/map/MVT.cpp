#include "map/MVT.hpp"
#include <cstring>

namespace MVT {
namespace {
struct Reader {
  const std::uint8_t *p, *e;
  bool more() const { return p < e; }
  std::uint64_t varint() { std::uint64_t v = 0; int s = 0; while (p < e) { const std::uint8_t b = *p++; v |= std::uint64_t(b & 0x7f) << s; if (!(b & 0x80)) break; s += 7; } return v; }
  void key(std::uint32_t &field, std::uint32_t &wire) { const std::uint64_t k = varint(); field = std::uint32_t(k >> 3); wire = std::uint32_t(k & 7); }
  Reader sub() { const std::uint64_t n = varint(); Reader r{p, p + n}; p += n; return r; }
  void skip(std::uint32_t wire) {
    if (wire == 0) varint(); else if (wire == 1) p += 8; else if (wire == 2) p += varint(); else if (wire == 5) p += 4;
  }
  void packed(std::vector<std::uint32_t> &out) { Reader r = sub(); while (r.more()) out.push_back(std::uint32_t(r.varint())); }
};
Value readValue(Reader r) {
  Value v;
  while (r.more()) {
    std::uint32_t f, w; r.key(f, w);
    switch (f) {
    case 1: { Reader s = r.sub(); v.kind = Value::STR; v.s.assign(reinterpret_cast<const char *>(s.p), std::size_t(s.e - s.p)); break; }
    case 2: { float x; std::memcpy(&x, r.p, 4); r.p += 4; v.kind = Value::NUM; v.d = x; break; }
    case 3: { double x; std::memcpy(&x, r.p, 8); r.p += 8; v.kind = Value::NUM; v.d = x; break; }
    case 4: v.kind = Value::NUM; v.d = double(std::int64_t(r.varint())); break;
    case 5: v.kind = Value::NUM; v.d = double(r.varint()); break;
    case 6: { const std::uint64_t z = r.varint(); v.kind = Value::NUM; v.d = double(std::int64_t((z >> 1) ^ (~(z & 1) + 1))); break; }
    case 7: v.kind = Value::BOOL; v.b = r.varint() != 0; break;
    default: r.skip(w);
    }
  }
  return v;
}
Feature readFeature(Reader r) {
  Feature ft;
  while (r.more()) {
    std::uint32_t f, w; r.key(f, w);
    if (f == 1) ft.id = r.varint();
    else if (f == 2 && w == 2) r.packed(ft.tags);
    else if (f == 3) ft.type = int(r.varint());
    else if (f == 4 && w == 2) r.packed(ft.geom);
    else r.skip(w);
  }
  return ft;
}
}

const Value *Layer::prop(const Feature &f, const char *key) const {
  for (std::size_t i = 0; i + 1 < f.tags.size(); i += 2)
    if (f.tags[i] < keys.size() && keys[f.tags[i]] == key) return f.tags[i + 1] < values.size() ? &values[f.tags[i + 1]] : nullptr;
  return nullptr;
}
const Layer *Tile::layer(const char *name) const { for (const Layer &l : layers) if (l.name == name) return &l; return nullptr; }

bool decode(const std::vector<std::uint8_t> &data, Tile &out) {
  out.layers.clear();
  Reader t{data.data(), data.data() + data.size()};
  while (t.more()) {
    std::uint32_t f, w; t.key(f, w);
    if (f != 3 || w != 2) { t.skip(w); continue; }
    Reader r = t.sub();
    Layer L;
    while (r.more()) {
      std::uint32_t lf, lw; r.key(lf, lw);
      if (lf == 1) { Reader s = r.sub(); L.name.assign(reinterpret_cast<const char *>(s.p), std::size_t(s.e - s.p)); }
      else if (lf == 2) L.features.push_back(readFeature(r.sub()));
      else if (lf == 3) { Reader s = r.sub(); L.keys.emplace_back(reinterpret_cast<const char *>(s.p), std::size_t(s.e - s.p)); }
      else if (lf == 4) L.values.push_back(readValue(r.sub()));
      else if (lf == 5) L.extent = std::uint32_t(r.varint());
      else r.skip(lw);
    }
    out.layers.push_back(std::move(L));
  }
  return !out.layers.empty();
}

void geometry(const Feature &f, std::vector<Ring> &out) {
  out.clear();
  int x = 0, y = 0;
  const auto zz = [](std::uint32_t n) { return int((n >> 1) ^ (~(n & 1) + 1)); };
  for (std::size_t i = 0; i < f.geom.size();) {
    const std::uint32_t cmd = f.geom[i] & 7, count = f.geom[i] >> 3; ++i;
    if (cmd == 1 || cmd == 2) {
      for (std::uint32_t k = 0; k < count && i + 1 < f.geom.size(); ++k, i += 2) {
        x += zz(f.geom[i]); y += zz(f.geom[i + 1]);
        if (cmd == 1) out.emplace_back();
        if (!out.empty()) out.back().push_back({x, y});
      }
    } else if (cmd == 7) { if (!out.empty() && !out.back().empty()) out.back().push_back(out.back().front()); }
    else break;
  }
}

double ringArea(const Ring &r) {
  double a = 0;
  for (std::size_t i = 0, n = r.size(); i + 1 < n; ++i) a += double(r[i].x) * r[i + 1].y - double(r[i + 1].x) * r[i].y;
  return a * 0.5;
}
}
