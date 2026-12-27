#pragma once
#include <atomic>
/** Sinal de vida dos testes: quem está trabalhando soma 1 em `pulso`; `tools/TempoTeste` encerra o teste se ele parar. Fora dos testes ninguém lê. */
namespace Vigia { inline std::atomic<unsigned> pulso{0}; }
