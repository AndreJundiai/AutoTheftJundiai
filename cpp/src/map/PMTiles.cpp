#include "map/PMTiles.hpp"
#include "net/Http.hpp"
#include <zlib.h>
#include <cstring>

bool gunzip(const std::vector<std::uint8_t> &in, std::vector<std::uint8_t> &out) {
  out.clear();
  if (in.empty()) return false;
  z_stream s{};
  if (inflateInit2(&s, 16 + MAX_WBITS) != Z_OK) return false;
  s.next_in = const_cast<Bytef *>(in.data()); s.avail_in = uInt(in.size());
  std::uint8_t buf[65536];
  int r;
  do {
    s.next_out = buf; s.avail_out = sizeof buf;
    r = inflate(&s, Z_NO_FLUSH);
    if (r != Z_OK && r != Z_STREAM_END) { inflateEnd(&s); return false; }
    out.insert(out.end(), buf, buf + (sizeof buf - s.avail_out));
  } while (r != Z_STREAM_END);
  inflateEnd(&s);
  return true;
}

static std::uint64_t varint(const std::uint8_t *&p, const std::uint8_t *e) {
  std::uint64_t v = 0; int shift = 0;
  while (p < e) { const std::uint8_t b = *p++; v |= std::uint64_t(b & 0x7f) << shift; if (!(b & 0x80)) break; shift += 7; }
  return v;
}

std::uint64_t PMTiles::zxyToTileId(int z, std::uint32_t x, std::uint32_t y) {
  std::uint64_t acc = 0;
  for (int t = 0; t < z; ++t) acc += std::uint64_t(1) << (2 * t);
  const std::uint64_t n = std::uint64_t(1) << z;
  std::uint64_t d = 0, tx = x, ty = y;
  for (std::uint64_t s = n / 2; s >= 1; s /= 2) {
    const std::uint64_t rx = (tx & s) ? 1 : 0, ry = (ty & s) ? 1 : 0;
    d += s * s * ((3 * rx) ^ ry);
    if (ry == 0) { if (rx == 1) { tx = s - 1 - tx; ty = s - 1 - ty; } std::swap(tx, ty); }
  }
  return acc + d;
}

bool PMTiles::range(std::uint64_t off, std::uint64_t len, std::vector<std::uint8_t> &out, const std::string &cacheName) {
  const std::string path = Http::cacheDir() + "/" + key + "/" + cacheName;
  if (Http::readFile(path, out) && out.size() == len) return true;
  const long code = Http::get(url, out, off, len);
  if ((code != 206 && code != 200) || out.size() != len) return false;
  Http::writeFile(path, out);
  return true;
}

bool PMTiles::header() {
  if (hOk) return true;
  std::vector<std::uint8_t> b;
  if (!range(0, 16384, b, "cabecalho.bin") || std::memcmp(b.data(), "PMTiles", 7) != 0 || b[7] != 3) return false;
  auto u64 = [&](int o) { std::uint64_t v; std::memcpy(&v, b.data() + o, 8); return v; }; // arquivo é little-endian
  h.rootOff = u64(8); h.rootLen = u64(16); h.leafOff = u64(40); h.leafLen = u64(48); h.dataOff = u64(56);
  h.internalComp = b[97]; h.tileComp = b[98];
  h.first16k = std::move(b);
  hOk = true;
  return true;
}

const std::vector<PMTiles::Entry> *PMTiles::dir(std::uint64_t off, std::uint64_t len) {
  auto it = dirs.find(off);
  if (it != dirs.end()) return &it->second;
  std::vector<std::uint8_t> raw, dec;
  if (off + len <= h.first16k.size()) raw.assign(h.first16k.begin() + off, h.first16k.begin() + off + len);
  else if (!range(off, len, raw, "dir-" + std::to_string(off) + ".bin")) return nullptr;
  if (h.internalComp == 2) { if (!gunzip(raw, dec)) return nullptr; } else dec = raw;
  const std::uint8_t *p = dec.data(), *e = p + dec.size();
  const std::uint64_t n = varint(p, e);
  std::vector<Entry> E(n);
  std::uint64_t last = 0;
  for (auto &x : E) { last += varint(p, e); x.tileId = last; }
  for (auto &x : E) x.runLength = std::uint32_t(varint(p, e));
  for (auto &x : E) x.length = varint(p, e);
  for (std::size_t i = 0; i < E.size(); ++i) { const std::uint64_t v = varint(p, e); E[i].offset = (v == 0 && i > 0) ? E[i - 1].offset + E[i - 1].length : v - 1; }
  return &(dirs[off] = std::move(E));
}

bool PMTiles::tile(int z, int x, int y, std::vector<std::uint8_t> &out) {
  out.clear();
  const std::string tname = "tiles/" + std::to_string(z) + "-" + std::to_string(x) + "-" + std::to_string(y) + ".mvt";
  const std::string cpath = Http::cacheDir() + "/" + key + "/" + tname;
  if (Http::readFile(cpath, out)) return !out.empty(); // tile já descomprimido no cache
  std::uint64_t dataOff = 0, tOff = 0, tLen = 0; std::uint8_t comp = 0;
  {
    std::lock_guard<std::mutex> lk(m); // diretórios: um pedido por vez (os tiles em si baixam em paralelo)
    if (!header()) return false;
    const std::uint64_t id = zxyToTileId(z, std::uint32_t(x), std::uint32_t(y));
    std::uint64_t off = h.rootOff, len = h.rootLen;
    for (int depth = 0; depth < 4; ++depth) {
      const std::vector<Entry> *E = dir(off, len);
      if (!E || E->empty()) return false;
      // busca binária pelo último tileId <= id
      std::size_t lo = 0, hi = E->size();
      while (lo < hi) { const std::size_t mid = (lo + hi) / 2; if ((*E)[mid].tileId <= id) lo = mid + 1; else hi = mid; }
      if (lo == 0) return false;
      const Entry &en = (*E)[lo - 1];
      if (en.runLength > 0) { if (en.tileId != id && id - en.tileId >= en.runLength) return false; dataOff = h.dataOff; tOff = en.offset; tLen = en.length; comp = h.tileComp; break; }
      off = h.leafOff + en.offset; len = en.length; // diretório-folha
    }
    if (!tLen) return false;
  }
  std::vector<std::uint8_t> raw;
  if (Http::get(url, raw, dataOff + tOff, tLen) != 206 || raw.size() != tLen) return false;
  if (comp == 2) { if (!gunzip(raw, out)) return false; } else out = std::move(raw);
  Http::writeFile(cpath, out);
  return true;
}
