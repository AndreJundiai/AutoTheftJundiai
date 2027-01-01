#pragma once
#include <cstdint>
#include <string>
#include <vector>
/**
 * HTTP (libcurl) com cache em disco. Usado SÓ nas threads de carregamento do mapa, nunca no laço do jogo.
 * Respeita o proxy do sistema (https_proxy) e o certificado de CA de CURL_CA_BUNDLE / SSL_CERT_FILE.
 */
namespace Http {
void init();     // uma vez, no início (thread principal)
void shutdown();
/** GET (com faixa de bytes opcional: rangeLen > 0). Retorna o código HTTP (206/200 = ok) ou 0 se falhou. */
long get(const std::string &url, std::vector<std::uint8_t> &out, std::uint64_t rangeStart = 0, std::uint64_t rangeLen = 0);
/** Pedidos que falharam em seguida (0 = o último deu certo) e o código do último erro (0 = sem resposta). */
int falhasSeguidas();
long ultimoErro();
/** Algum pedido DESTA thread falhou? Quem monta uma peça do mapa zera antes e confere depois: falha de rede não é "aqui não tem nada". */
bool &falhouAqui();
/** Pasta do cache do mapa (ATJ_CACHE ou ./cache-mapa). */
const std::string &cacheDir();
bool readFile(const std::string &path, std::vector<std::uint8_t> &out);
void writeFile(const std::string &path, const std::vector<std::uint8_t> &data);
}
