#pragma once
#include "audio/Som.hpp"
#include "game/CarModels.hpp"
/** O som do motor de cada tipo de veículo (dados). O que não está aqui usa o motor do carro de passeio. */
constexpr Som::Timbre timbreDe(CarType t) {
  switch (t) { //                    agudo  diesel marcha volume corrente
    case CarType::HATCH:      return {1.12f, 0.f,   26.f,  0.90f, false};
    case CarType::PICAPE:     return {0.80f, 0.45f, 27.f,  1.10f, false};
    case CarType::ESPORTIVO:  return {1.38f, 0.f,   38.f,  1.20f, false};
    case CarType::SUV:        return {0.88f, 0.f,   30.f,  1.00f, false};
    case CarType::FURGAO:     return {0.78f, 0.55f, 25.f,  1.05f, false};
    case CarType::AMBULANCIA: return {0.80f, 0.50f, 28.f,  1.05f, false};
    case CarType::ONIBUS:     return {0.55f, 0.80f, 18.f,  1.30f, false};
    case CarType::CAMINHAO:   return {0.50f, 1.00f, 16.f,  1.35f, false};
    case CarType::TRATOR:     return {0.36f, 1.00f, 14.f,  1.35f, false};
    case CarType::MOTO:       return {1.75f, 0.f,   28.f,  1.00f, false};
    case CarType::BICICLETA:  return {1.00f, 0.f,   28.f,  0.f,   true};
    default:                  return {};
  }
}
