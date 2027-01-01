#include "net/Http.hpp"
#include "platform/Plataforma.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

// ======================================================================================================
// PC: libcurl.  Android: HttpURLConnection do próprio sistema, chamado por JNI (sem compilar curl e TLS
// para o celular, e os certificados de CA são os do aparelho).
// ======================================================================================================
#if defined(__ANDROID__)
#include <android_native_app_glue.h>
#include <jni.h>
#include <pthread.h>
extern "C" struct android_app *GetAndroidApp(void); // do raylib (rcore_android.c)
// O raylib embrulha o fopen (-Wl,--wrap=fopen) para ler os assets do APK. Para o cache (caminho absoluto,
// threads de carregamento) usamos o fopen original: o embrulho usa TextFormat, que não é seguro entre threads.
extern "C" FILE *__real_fopen(const char *, const char *);
static FILE *abrir(const char *p, const char *m) { return __real_fopen(p, m); }
#elif defined(__EMSCRIPTEN__)
#include <emscripten/fetch.h>
#include <emscripten/threading.h>
static FILE *abrir(const char *p, const char *m) { return std::fopen(p, m); }
#else
#include <curl/curl.h>
static FILE *abrir(const char *p, const char *m) { return std::fopen(p, m); }
#endif

namespace Http {
#if defined(__ANDROID__)
namespace {
JavaVM *gVm = nullptr;
pthread_key_t gChave;
// cada thread que chama get() fica presa à JVM; solta quando a thread termina
void soltar(void *) { if (gVm) gVm->DetachCurrentThread(); }
JNIEnv *env() {
  JNIEnv *e = nullptr;
  if (gVm->GetEnv(reinterpret_cast<void **>(&e), JNI_VERSION_1_6) == JNI_OK) return e;
  if (gVm->AttachCurrentThread(&e, nullptr) != JNI_OK) return nullptr;
  pthread_setspecific(gChave, e);
  return e;
}
// true (e limpa) se a última chamada Java lançou exceção
bool falhou(JNIEnv *e) { if (!e->ExceptionCheck()) return false; e->ExceptionClear(); return true; }
}

void init() {
  gVm = GetAndroidApp()->activity->vm;
  pthread_key_create(&gChave, soltar);
}
void shutdown() {}

static long pedir(const std::string &url, std::vector<std::uint8_t> &out, std::uint64_t start, std::uint64_t len) {
  out.clear();
  JNIEnv *e = env();
  if (!e || e->PushLocalFrame(32) != JNI_OK) return 0;
  long code = 0;
  do {
    jclass cURL = e->FindClass("java/net/URL");
    jclass cConn = e->FindClass("java/net/HttpURLConnection");
    jclass cIn = e->FindClass("java/io/InputStream");
    if (falhou(e) || !cURL || !cConn || !cIn) break;
    jobject u = e->NewObject(cURL, e->GetMethodID(cURL, "<init>", "(Ljava/lang/String;)V"), e->NewStringUTF(url.c_str()));
    if (falhou(e) || !u) break;
    jobject c = e->CallObjectMethod(u, e->GetMethodID(cURL, "openConnection", "()Ljava/net/URLConnection;"));
    if (falhou(e) || !c) break;
    const jmethodID setProp = e->GetMethodID(cConn, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
    e->CallVoidMethod(c, e->GetMethodID(cConn, "setConnectTimeout", "(I)V"), jint(15000));
    e->CallVoidMethod(c, e->GetMethodID(cConn, "setReadTimeout", "(I)V"), jint(60000));
    e->CallVoidMethod(c, e->GetMethodID(cConn, "setInstanceFollowRedirects", "(Z)V"), jboolean(true));
    e->CallVoidMethod(c, setProp, e->NewStringUTF("User-Agent"), e->NewStringUTF("ResenhaAutoJundiai/0.2 (Android)"));
    // sem gzip automático: a faixa de bytes (PMTiles) tem que vir exatamente como está no servidor
    e->CallVoidMethod(c, setProp, e->NewStringUTF("Accept-Encoding"), e->NewStringUTF("identity"));
    if (len > 0) {
      char range[80];
      std::snprintf(range, sizeof range, "bytes=%llu-%llu", (unsigned long long)start, (unsigned long long)(start + len - 1));
      e->CallVoidMethod(c, setProp, e->NewStringUTF("Range"), e->NewStringUTF(range));
    }
    if (falhou(e)) break;
    const jint rc = e->CallIntMethod(c, e->GetMethodID(cConn, "getResponseCode", "()I"));
    if (falhou(e)) break;
    if (rc >= 200 && rc < 300) {
      jobject in = e->CallObjectMethod(c, e->GetMethodID(cConn, "getInputStream", "()Ljava/io/InputStream;"));
      if (falhou(e) || !in) break;
      const jmethodID read = e->GetMethodID(cIn, "read", "([B)I");
      jbyteArray buf = e->NewByteArray(64 * 1024);
      bool ok = buf != nullptr;
      while (ok) {
        const jint n = e->CallIntMethod(in, read, buf);
        if (falhou(e)) { ok = false; break; }
        if (n < 0) break;
        const std::size_t at = out.size();
        out.resize(at + std::size_t(n));
        e->GetByteArrayRegion(buf, 0, n, reinterpret_cast<jbyte *>(out.data() + at));
      }
      e->CallVoidMethod(in, e->GetMethodID(cIn, "close", "()V"));
      falhou(e);
      if (!ok) { out.clear(); e->CallVoidMethod(c, e->GetMethodID(cConn, "disconnect", "()V")); falhou(e); break; }
    }
    e->CallVoidMethod(c, e->GetMethodID(cConn, "disconnect", "()V"));
    falhou(e);
    code = rc;
  } while (false);
  e->PopLocalFrame(nullptr);
  return code;
}

const std::string &cacheDir() {
  static const std::string d = [] { const char *v = std::getenv("ATJ_CACHE"); return v ? std::string(v) : Plataforma::pastaGravavel() + "cache-mapa"; }();
  return d;
}
#elif defined(__EMSCRIPTEN__)
// ======================================================================================================
// Navegador (WebAssembly): fetch do próprio navegador, SÍNCRONO — permitido porque get() só roda nas threads
// de carregamento (Web Workers), nunca na thread principal. O cache HTTP do navegador guarda as respostas.
// ======================================================================================================
void init() {}
void shutdown() {}

static long pedir(const std::string &url, std::vector<std::uint8_t> &out, std::uint64_t start, std::uint64_t len) {
  out.clear();
  if (emscripten_is_main_browser_thread()) return 0; // fetch síncrono travaria a página
  emscripten_fetch_attr_t a;
  emscripten_fetch_attr_init(&a);
  std::snprintf(a.requestMethod, sizeof a.requestMethod, "GET");
  a.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY | EMSCRIPTEN_FETCH_SYNCHRONOUS | EMSCRIPTEN_FETCH_REPLACE;
  a.timeoutMSecs = 60000;
  char range[80];
  const char *hdr[] = {"Range", range, nullptr};
  if (len > 0) {
    std::snprintf(range, sizeof range, "bytes=%llu-%llu", (unsigned long long)start, (unsigned long long)(start + len - 1));
    a.requestHeaders = hdr;
  }
  emscripten_fetch_t *f = emscripten_fetch(&a, url.c_str());
  if (!f) return 0;
  const long code = f->status;
  if (code >= 200 && code < 300 && f->numBytes > 0) out.assign(reinterpret_cast<const std::uint8_t *>(f->data), reinterpret_cast<const std::uint8_t *>(f->data) + f->numBytes);
  emscripten_fetch_close(f);
  return code;
}

const std::string &cacheDir() {
  static const std::string d = Plataforma::pastaGravavel() + "cache-mapa";
  return d;
}
#else
void init() { curl_global_init(CURL_GLOBAL_DEFAULT); }
void shutdown() { curl_global_cleanup(); }

static size_t onData(char *p, size_t s, size_t n, void *ud) {
  auto *v = static_cast<std::vector<std::uint8_t> *>(ud);
  v->insert(v->end(), p, p + s * n);
  return s * n;
}

static long pedir(const std::string &url, std::vector<std::uint8_t> &out, std::uint64_t start, std::uint64_t len) {
  out.clear();
  CURL *c = curl_easy_init();
  if (!c) return 0;
  curl_easy_setopt(c, CURLOPT_URL, url.c_str());
  curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, onData);
  curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
  curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
  curl_easy_setopt(c, CURLOPT_TIMEOUT, 60L);
  curl_easy_setopt(c, CURLOPT_USERAGENT, "ResenhaAutoJundiai/0.2");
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
#endif

static std::atomic<int> gSeguidas{0}; static std::atomic<long> gCodigo{0};
long get(const std::string &url, std::vector<std::uint8_t> &out, std::uint64_t start, std::uint64_t len) {
  const long c = pedir(url, out, start, len);
  if (c >= 200 && c < 300) gSeguidas = 0; else { ++gSeguidas; gCodigo = c; falhouAqui() = true; }
  return c;
}
int falhasSeguidas() { return gSeguidas; }
long ultimoErro() { return gCodigo; }
bool &falhouAqui() { static thread_local bool f = false; return f; }

#if defined(__EMSCRIPTEN__)
// no navegador o cache em disco seria só uma cópia em memória (MEMFS): quem guarda é o cache HTTP do navegador
static bool semCache(const std::string &path) { return path.compare(0, cacheDir().size(), cacheDir()) == 0; }
#else
static bool semCache(const std::string &) { return false; }
#endif

bool readFile(const std::string &path, std::vector<std::uint8_t> &out) {
  if (semCache(path)) return false;
  FILE *f = abrir(path.c_str(), "rb");
  if (!f) return false;
  out.clear();
  std::uint8_t buf[64 * 1024];
  for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) out.insert(out.end(), buf, buf + n);
  std::fclose(f);
  return true;
}
void writeFile(const std::string &path, const std::vector<std::uint8_t> &data) {
  if (semCache(path)) return;
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
  const std::string tmp = path + ".tmp";
  FILE *f = abrir(tmp.c_str(), "wb");
  if (!f) return;
  const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
  std::fclose(f);
  if (ok) std::filesystem::rename(tmp, path, ec); // grava inteiro ou nada (outra thread nunca lê pela metade)
  else std::filesystem::remove(tmp, ec);
}
}
