#include "net/Http.hpp"
#include <curl/curl.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace Http {
void init() { curl_global_init(CURL_GLOBAL_DEFAULT); }
void shutdown() { curl_global_cleanup(); }

static size_t onData(char *p, size_t s, size_t n, void *ud) {
  auto *v = static_cast<std::vector<std::uint8_t> *>(ud);
  v->insert(v->end(), p, p + s * n);
  return s * n;
}

long get(const std::string &url, std::vector<std::uint8_t> &out, std::uint64_t start, std::uint64_t len) {
  out.clear();
  CURL *c = curl_easy_init();
  if (!c) return 0;
  curl_easy_setopt(c, CURLOPT_URL, url.c_str());
  curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, onData);
  curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
  curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
  curl_easy_setopt(c, CURLOPT_TIMEOUT, 60L);
  curl_easy_setopt(c, CURLOPT_USERAGENT, "AutoTheftJundiai-cpp/0.2");
  if (const char *ca = std::getenv("CURL_CA_BUNDLE")) curl_easy_setopt(c, CURLOPT_CAINFO, ca);
  else if (const char *ca2 = std::getenv("SSL_CERT_FILE")) curl_easy_setopt(c, CURLOPT_CAINFO, ca2);
  char range[64];
  if (len > 0) { std::snprintf(range, sizeof range, "%llu-%llu", (unsigned long long)start, (unsigned long long)(start + len - 1)); curl_easy_setopt(c, CURLOPT_RANGE, range); }
  long code = 0;
  if (curl_easy_perform(c) == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
  curl_easy_cleanup(c);
  return code;
}

const std::string &cacheDir() {
  static const std::string d = [] { const char *e = std::getenv("ATJ_CACHE"); return std::string(e ? e : "cache-mapa"); }();
  return d;
}
bool readFile(const std::string &path, std::vector<std::uint8_t> &out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  out.assign(std::istreambuf_iterator<char>(f), {});
  return true;
}
void writeFile(const std::string &path, const std::vector<std::uint8_t> &data) {
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
  const std::string tmp = path + ".tmp";
  { std::ofstream f(tmp, std::ios::binary); f.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size())); }
  std::filesystem::rename(tmp, path, ec); // grava inteiro ou nada (outra thread nunca lê pela metade)
}
}
