#pragma once
/**
 * TROCA DE PROGRAMA NA PLACA DE VÍDEO: religa um programa que já existe com outro par de shaders, mantendo o id.
 * Os materiais guardam cópias do id: assim a troca vale para todos (mapa, carros, pessoas, loja) sem avisar cada um.
 * Depois de religar, os locais dos uniforms mudam e os valores voltam a zero: quem chama refaz a tabela (ver Fog::variante).
 */
namespace Programa {
/** false = um dos shaders não compilou ou não ligou; o programa antigo continua valendo só se a compilação é que falhou. */
bool religar(unsigned int id, const char *vs, const char *fs);
}
