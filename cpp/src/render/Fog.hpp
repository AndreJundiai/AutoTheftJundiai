#pragma once
#include "raylib.h"
#include "raymath.h"
#include "render/Agua.hpp"
#include "render/FogLeve.hpp"
#include "render/Glsl.hpp"
#include "render/Materiais.hpp"
#include "render/Programa.hpp"
/**
 * SHADER DO MUNDO (um só para mapa, carros, pessoas e árvores — compilado uma vez na abertura).
 * Porte para GLSL 330 dos materiais do jogo JS (src/map/WorldBuilder.js):
 *  - o material de cada vértice vem em texcoord2.x (ver Mat em render/MeshData.hpp) e as coordenadas em metros em texcoord;
 *  - fachadas por tipo de prédio (casa com porta/janela/garagem, comércio com vitrine e toldo, galpão com portão,
 *    tijolo aparente, pele de vidro, igreja com vitrais, muro), janelas acesas à noite;
 *  - telha cerâmica, laje, asfalto com faixas pintadas e faixa de pedestre, calçada (mosaico português no Centro),
 *    grama com manchas, água com reflexo do céu, trilho com dormentes;
 *  - luz: sol + céu/chão (hemisfério) com SOMBRA (mapa de sombra do sol, PCF 3×3) e cores da hora do dia (Timecyc);
 *  - névoa exponencial² com a cor do horizonte e o clarão do sol (a mesma conta do céu, render/Ceu.hpp: não há emenda);
 *  - noite: os postes mais perto (uLuz, ver render/Luzes.hpp) e o farol do carro do jogador iluminam de verdade;
 *  - folhagem (21) balança com o vento e tem borda recortada; lataria, vidro, farol e lanterna dos carros (22–25).
 * Material 0 = cor do vértice × textura (o Nathan, gente da rua, objetos lisos).
 * Tudo que se repete na fachada é suavizado pelo tamanho do pixel (faixa()): sem chuvisco de longe.
 */
namespace Fog {
inline const char *VS = R"(#version 330
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec2 vertexTexCoord2; in vec3 vertexNormal; in vec4 vertexColor;
in vec4 vertexBoneIndices; in vec4 vertexBoneWeights; // pessoas da rua (render/Multidao): esqueleto animado na GPU
uniform mat4 mvp; uniform mat4 matModel;
uniform float time; uniform vec3 uTela; // uTela: metade da largura e da altura da imagem e distância focal, em pixels
uniform mat4 boneMatrices[24]; uniform float uSkin; // uSkin = 1 só enquanto a Multidao desenha
uniform vec4 uPecas; uniform vec3 uDobra; uniform vec3 uVolante; uniform vec4 uDano; uniform vec2 uMeia; // uDano: amassado frente, trás, esquerda, direita (0..1); uMeia: meia largura e meio comprimento · carro: abertura das portas (rad), giro do volante; dobradiça; centro do volante
out vec2 fragTexCoord; out vec2 fragInf; out vec4 fragColor; out vec3 fragPos; out vec3 fragNormal;
#ifndef LEVE
out vec3 fragCorpo; // pessoa: o ponto na pose de repouso (as dobras da roupa andam com ela); 0 no resto
#endif
#ifdef LEVE // luz pronta no vértice (ver render/FogLeve.hpp)
out vec3 fragLuz; out float fragSol;
uniform vec3 sunDir; uniform vec3 uSH[4]; uniform float night; uniform vec4 uLuz[12]; uniform float uNLuz;
#endif
void main() {
  fragTexCoord = vertexTexCoord; fragInf = vertexTexCoord2; fragColor = vertexColor;
  vec4 p = vec4(vertexPosition, 1.0); vec3 n = vertexNormal;
#ifndef LEVE
  fragCorpo = uSkin > 0.5 ? vertexPosition : vec3(0.0);
#endif
#ifdef LEVE
  if (uSkin > 0.5) fragInf.y = abs(vertexPosition.x) > 0.27 ? max(vertexPosition.y, 1.0) : vertexPosition.y; // altura no corpo, para a cor da roupa
#endif
  if (uSkin > 0.5) {
    mat4 sk = vertexBoneWeights.x * boneMatrices[int(vertexBoneIndices.x)] + vertexBoneWeights.y * boneMatrices[int(vertexBoneIndices.y)]
            + vertexBoneWeights.z * boneMatrices[int(vertexBoneIndices.z)] + vertexBoneWeights.w * boneMatrices[int(vertexBoneIndices.w)];
    p = sk * p; n = mat3(sk) * n;
  }
  if (uDano.x + uDano.y + uDano.z + uDano.w > 0.0) { // lataria amassada: a chapa entra na direção da batida, com ondulação
    float o1 = sin(p.x * 7.0 + p.y * 9.0) * 0.5 + 0.5, o2 = sin(p.z * 6.0 - p.y * 8.0) * 0.5 + 0.5;
    float a = smoothstep(0.45, 1.0, p.z / uMeia.y) * uDano.x, b = smoothstep(0.45, 1.0, -p.z / uMeia.y) * uDano.y;
    float l = smoothstep(0.55, 1.0, p.x / uMeia.x) * uDano.z, r = smoothstep(0.55, 1.0, -p.x / uMeia.x) * uDano.w;
    p.z += (b - a) * (0.16 + 0.34 * o1); p.x += (r - l) * (0.05 + 0.17 * o2); p.y += (a + b) * 0.10 * (o1 - 0.35);
    n = normalize(n + vec3(o2 - 0.5, o1 - 0.5, o1 * o2 - 0.25) * (a + b + l + r) * 0.9);
  }
  float pt = floor((vertexTexCoord2.x - floor(vertexTexCoord2.x + 0.5)) * 20.0 + 0.5); // peça móvel do carro (tools/blender/carros.py, PARTES)
  if (pt > 0.5 && pt < 2.5) { // portas da frente: giram na dobradiça
    float e = pt < 1.5 ? 1.0 : -1.0, a = pt < 1.5 ? -uPecas.x : uPecas.y, s = sin(a), k = cos(a);
    vec3 o = vec3(uDobra.x * e, 0.0, uDobra.z), q = p.xyz - o;
    p.xyz = o + vec3(q.x * k + q.z * s, q.y, q.z * k - q.x * s); n = vec3(n.x * k + n.z * s, n.y, n.z * k - n.x * s);
  } else if (pt > 2.5 && pt < 3.5) { // volante: gira no eixo da coluna (28 graus de inclinação)
    vec3 e = vec3(0.0, -0.46947, 0.88295), q = p.xyz - uVolante; float s = sin(uPecas.z), k = cos(uPecas.z);
    p.xyz = uVolante + q * k + cross(e, q) * s + e * (dot(e, q) * (1.0 - k)); n = n * k + cross(e, n) * s + e * (dot(e, n) * (1.0 - k));
  }
  if (vertexTexCoord2.x > 20.5 && vertexTexCoord2.x < 21.5) { // folhagem: uv.y = quanto balança (0 no galho, 1 na ponta)
    float a = time * 1.3 + p.x * 0.35 + p.z * 0.27;
    p.xz += vec2(sin(a) + 0.4 * sin(a * 2.7), cos(a * 0.8)) * 0.055 * vertexTexCoord.y;
  }
  fragPos = (matModel * p).xyz;
  fragNormal = mat3(matModel) * n;
#ifdef LEVE
  vec3 N = normalize(fragNormal);
  fragNormal = N; fragSol = max(dot(N, sunDir), 0.0); fragLuz = max(uSH[0] + uSH[1] * N.x + uSH[2] * N.y + uSH[3] * N.z, 0.0);
  if (night > 0.01) {
    vec3 soma = vec3(0.0);
    for (int i = 0; i < 6; i++) { // postes mais perto: alcance de 22 m
      if (float(i) >= uNLuz) break;
      vec3 L = uLuz[i].xyz - fragPos; float d2 = dot(L, L), a = max(1.0 - d2 / 484.0, 0.0);
      soma += vec3(1.0, 0.74, 0.42) * (uLuz[i].w * a * a * (0.22 + 0.78 * max(dot(N, L * inversesqrt(d2 + 0.01)), 0.0)));
    }
    fragLuz += 1.20 * (1.0 - exp(-soma * 0.62)) * night;
  }
#endif
  gl_Position = mvp * p;
  if (vertexTexCoord.x > 900.0 && vertexTexCoord2.x < 0.5) { // fio (map/Cenario::fios): o vértice está no eixo e engorda na tela, nunca menos que um pixel — mais fino, virava pontinhos no céu
    vec4 q = mvp * vec4(vertexPosition + vertexNormal, 1.0); fragTexCoord = vec2(0.5); n = vec3(0.0, 1.0, 0.0);
    if (q.w > 0.05 && gl_Position.w > 0.05) {
      vec2 d = (q.xy / q.w - gl_Position.xy / gl_Position.w) * uTela.xy; float L = length(d);
      if (L > 1e-4) gl_Position.xy += vec2(-d.y, d.x) / L * ((vertexTexCoord.x - 1000.0) * max(vertexTexCoord.y * uTela.z / gl_Position.w, 0.6) * gl_Position.w) / uTela.xy;
    }
  }
})";

inline const char *FS = R"(#version 330
in vec2 fragTexCoord; in vec2 fragInf; in vec4 fragColor; in vec3 fragPos; in vec3 fragNormal; in vec3 fragCorpo;
uniform sampler2D texture0; uniform vec4 colDiffuse;
uniform vec3 camPos; uniform vec3 fogColor; uniform float fogDensity;
uniform vec3 sunDir; uniform vec3 sunCol; uniform vec3 ambGround; uniform vec3 skyRefl;
uniform float night; uniform float time; uniform vec2 centro;
uniform mat4 lightVP; uniform sampler2D shadowMap; uniform float shadowOn; uniform float shadowTexel; uniform float uSombraLeve; uniform vec3 uSombraBorda; uniform float uFolga; uniform vec2 uPenumbra; // uSombraLeve: 1 = Médio, 4 leituras em vez de 9; -1 e -2 = penumbra leve e completa · uPenumbra: raio por distância, raio máximo
uniform vec4 uRecolor; uniform vec3 uShirt; uniform vec3 uPants; // gente de verdade (render/Gente): w = liga; xyz = tom de pele
uniform vec4 uLuz[12]; uniform float uNLuz;     // postes acesos mais perto: posição e força
uniform vec4 uFarol; uniform vec3 uFarolDir;    // farol do carro do jogador (w = força) e para onde aponta
uniform vec4 uLuzes;                            // carro: freio, seta esquerda, seta direita, farol aceso
uniform float uMolhado; uniform float uChuva;    // clima (world/Clima): chão molhado e chuva caindo, 0..1
uniform float uClarao;                          // clarão do sol no horizonte (0 à noite)
uniform vec3 uSH[4];                            // luz do céu por direção: média, x, y, z (render/Ambiente)
uniform sampler2D uAmbMapa;                     // o céu inteiro em 128x64, com reduções (reflexo)
uniform vec4 uEf;                               // efeitos ligados (render/Efeitos): reflexo do céu, materiais, marca do chão molhado, dobras da roupa
//MATERIAIS
uniform sampler2DArray uMatRel;             // inclinação (rg) e fresta escura (b) da mesma camada
out vec4 finalColor;

float hl(vec2 p) { p = fract(p * vec2(0.1031, 0.1130)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); } // igual ao de FogLeve e de map/Fachada
float hh(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
/** Cor do céu na direção R, borrada conforme a aspereza (0 = espelho). */
vec3 ceuEm(vec3 R, float asp) {
  if (uEf.x < 0.5) return mix(fogColor, skyRefl, clamp(R.y * 1.6, 0.0, 1.0)) * (0.35 + 0.65 * smoothstep(-0.25, 0.15, R.y));
  return textureLod(uAmbMapa, vec2(atan(R.z, R.x) * 0.15915494 + 0.5, asin(clamp(R.y, -1.0, 1.0)) * 0.31830989 + 0.5), asp * 5.0).rgb * 2.0;
}
#define CEU_AGUA(R) ceuEm(R, 0.05)
//AGUA
// step suavizado pela derivada na tela: faixas pintadas e juntas sem serrilhado (sobretudo vistas de lado)
float aas(float e, float x) { float w = (fwidth(x) + fwidth(e)) * 0.75 + 1e-4; return smoothstep(e - w, e + w, x); }
// quanto do pixel (largura w, na mesma unidade de x) cai entre a e b: bordas nítidas de perto, média de longe
float faixa(float x, float a, float b, float w) { return clamp((min(x + w * 0.5, b) - max(x - w * 0.5, a)) / w, 0.0, 1.0); }
float vnoise(vec2 p) {
  vec2 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f);
  // os quatro cantos de uma vez e sem seno: o ruído é chamado várias vezes por pixel
  vec4 a = fract((i.x + vec4(0.0, 1.0, 0.0, 1.0)) * 0.1031), b = fract((i.y + vec4(0.0, 0.0, 1.0, 1.0)) * 0.1031);
  vec4 d = a * (b + 33.33) + b * (a + 33.33) + a * (a + 33.33), h = fract((a + b + 2.0 * d) * (a + d));
  return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
}
/** Brilho do sol numa superfície de aspereza `asp` (GGX, a forma curta de Karis para celular). */
float brilhoSol(vec3 N, vec3 V, float asp) {
  vec3 H = normalize(V + sunDir); float nh = max(dot(N, H), 0.0), lh = max(dot(sunDir, H), 0.0), a = asp * asp, a2 = a * a, d = nh * nh * (a2 - 1.0) + 1.00001;
  return min(a2 / (d * d * max(0.1, lh * lh) * (asp * 4.0 + 2.0)), 40.0) * max(dot(N, sunDir), 0.0);
}
/** Quanto uma superfície reflete do ambiente: (fração que multiplica a cor do reflexo, fração branca da beirada). Aproximação de Karis. */
vec2 reflete(float asp, float nv) {
  vec4 r = asp * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
  return vec2(-1.04, 1.04) * (min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y) + r.zw;
}
vec3 luzesDaNoite(vec3 P, vec3 N) {
  vec3 soma = vec3(0.0);
  for (int i = 0; i < 12; i++) {
    if (float(i) >= uNLuz) break;
    vec3 L = uLuz[i].xyz - P; float d2 = dot(L, L);
    if (d2 > 484.0) continue; // alcance de 22 m
    float a = 1.0 - d2 / 484.0;
    soma += vec3(1.0, 0.74, 0.42) * (uLuz[i].w * a * a * (0.22 + 0.78 * max(dot(N, L * inversesqrt(d2 + 0.01)), 0.0)));
  }
  soma = 1.20 * (1.0 - exp(-soma * 0.62)); // várias lâmpadas juntas (ou parede colada no poste) não estouram
  if (uFarol.w > 0.0) {
    vec3 L = uFarol.xyz - P; float d = length(L) + 0.01; L /= d;
    float cone = smoothstep(0.80, 0.97, dot(-L, uFarolDir));
    soma += vec3(1.0, 0.94, 0.8) * (uFarol.w * cone * max(0.0, 1.0 - d / 45.0) * (0.35 + 0.65 * max(dot(N, L), 0.0)));
  }
  return soma;
}
// reflexo das lâmpadas e do farol no chão molhado
vec3 luzNoMolhado(vec3 P, vec3 N, vec3 V, float dureza) {
  vec3 soma = vec3(0.0), R = reflect(-V, N);
  for (int i = 0; i < 12; i++) {
    if (float(i) >= uNLuz) break;
    vec3 L = uLuz[i].xyz - P; float d2 = dot(L, L);
    if (d2 > 1600.0) continue;
    L *= inversesqrt(d2);
    vec3 e = vec3(R.x - L.x, (R.y - L.y) * 0.32, R.z - L.z); // esticado na vertical, como no asfalto de verdade
    soma += vec3(1.0, 0.74, 0.42) * (uLuz[i].w * exp(-dot(e, e) * dureza) * (1.0 - d2 / 1600.0));
  }
  return soma;
}
// relevo da textura: `r` = inclinação nas direções das coordenadas `p`; os eixos saem de como `p` muda na tela
vec3 inclina(vec3 N, vec3 P, vec2 p, vec2 r, float k) {
  vec3 a = cross(dFdy(P), N), b = cross(N, dFdx(P)); vec2 px = dFdx(p), py = dFdy(p);
  vec3 T = a * px.x + b * py.x, B = a * px.y + b * py.y;
  return normalize(N + (T * r.x + B * r.y) * (k * inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-24))));
}
// direção do olhar nas coordenadas da parede: x ao longo dela (como a uv), y para cima, z para dentro
vec3 paraDentro(vec3 V, vec3 N, vec3 P, vec2 uv) {
  vec3 T = cross(vec3(0.0, 1.0, 0.0), N); float s = dFdx(uv.x) * dot(dFdx(P), T) + dFdy(uv.x) * dot(dFdy(P), T);
  return vec3(s < 0.0 ? dot(V, T) : -dot(V, T), -V.y, max(dot(V, N), 0.12));
}
// contorno dos prédios do outro lado da rua no reflexo de um vidro (0 = céu)
float contorno(vec3 R) { float az = atan(R.x, R.z) * 9.0; return step(R.y, 0.04 + 0.20 * hh(vec2(floor(az), 7.0)) + 0.05 * hh(vec2(floor(az * 2.7), 2.0))); }
// parede do fundo e dos lados de uma loja (p em metros), conforme o ramo: mercado, roupas ou lanchonete
vec3 paredeLoja(vec2 p, float k, float ramo) {
  if (ramo < 0.45) { // prateleiras com produtos
    vec2 id = floor(p / vec2(0.2, 0.62)); float y = mod(p.y, 0.62), topo = 0.26 + 0.18 * hh(id + k);
    return y > topo ? vec3(0.42, 0.40, 0.37) : y < 0.04 ? vec3(0.78, 0.76, 0.72) : vec3(0.26) + 0.62 * vec3(hh(vec2(id.x, id.y + k)), hh(vec2(id.x, id.y + 3.0 + k)), hh(vec2(id.x, id.y + 8.0 - k)));
  }
  if (ramo < 0.72) { // araras de roupa em duas alturas
    float a = floor(p.y / 1.12), y = mod(p.y, 1.12), id = floor(p.x / 0.11), l = hh(vec2(id, a + k));
    vec3 pano = mix(vec3(0.80, 0.77, 0.72), mix(vec3(0.16, 0.20, 0.32), vec3(0.72, 0.28, 0.26), hh(vec2(id, a + k + 5.0))), step(0.35, l));
    return y > 1.02 && y < 1.05 ? vec3(0.35) : y > 0.42 - 0.25 * l && y < 1.0 ? pano * (0.75 + 0.35 * fract(p.x / 0.11)) : vec3(0.80, 0.75, 0.66);
  }
  vec2 q = vec2(mod(p.x, 1.7), p.y); // azulejo até 1,5 m e quadros de cardápio
  if (q.x > 0.3 && q.x < 1.4 && q.y > 1.62 && q.y < 2.25) return q.y > 2.08 ? vec3(0.75, 0.20, 0.12) : mix(vec3(0.10, 0.11, 0.10), vec3(0.75), step(0.55, fract(q.y * 9.0)) * step(hh(vec2(floor(q.y * 9.0), floor(q.x * 9.0) + k)), 0.6));
  return p.y < 1.5 ? vec3(0.86, 0.87, 0.84) * (1.0 - 0.18 * step(0.94, max(fract(p.x * 5.0), fract(p.y * 5.0)))) : vec3(0.88, 0.76, 0.52);
}
float sombra(vec3 p, vec3 n) {
  vec4 lp = lightVP * vec4(p + n * 0.12, 1.0);
  vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
  if (q.x <= 0.0 || q.x >= 1.0 || q.y <= 0.0 || q.y >= 1.0 || q.z >= 1.0) return 1.0;
  float s = 0.0;
  if (uSombraLeve < -0.5) { // sombra de verdade: nítida onde o objeto encosta, macia longe dele (o sol tem tamanho)
    float g = hh(floor(gl_FragCoord.xy * 0.5) + mod(floor(gl_FragCoord.xy), 2.0) * 7.0) * 6.2832, z = q.z - uFolga, soma = 0.0, n = 0.0; vec2 gx = vec2(cos(g), sin(g)), t = gx;
    int busca = uSombraLeve < -1.5 ? 8 : 5, pontos = uSombraLeve < -1.5 ? 14 : 8;
    for (int k = 0; k < busca; k++) { // quem está na frente do sol, e a que distância
      float d = texture(shadowMap, q.xy + t * (sqrt((float(k) + 0.5) / float(busca)) * uPenumbra.y)).r; if (d < z) { soma += d; n += 1.0; }
      t = vec2(t.x * -0.7374 - t.y * 0.6755, t.x * 0.6755 - t.y * 0.7374); // giro de ouro
    }
    if (n > 0.0) {
      float r = clamp((q.z - soma / n) * uPenumbra.x, shadowTexel * 0.9, uPenumbra.y); t = gx;
      for (int k = 0; k < pontos; k++) { s += z > texture(shadowMap, q.xy + t * (sqrt((float(k) + 0.5) / float(pontos)) * r)).r ? 0.0 : 1.0; t = vec2(t.x * -0.7374 - t.y * 0.6755, t.x * 0.6755 - t.y * 0.7374); }
      s /= float(pontos);
    } else s = 1.0;
  } else if (uSombraLeve > 0.5) { // os 4 texels vizinhos, pesados pela posição: borda lisa com menos da metade das leituras
    vec2 t = q.xy / shadowTexel - 0.5, f = fract(t), c = (floor(t) + 0.5) * shadowTexel; float z = q.z - uFolga;
    vec4 l = step(vec4(z), vec4(texture(shadowMap, c).r, texture(shadowMap, c + vec2(shadowTexel, 0.0)).r,
                                texture(shadowMap, c + vec2(0.0, shadowTexel)).r, texture(shadowMap, c + vec2(shadowTexel)).r));
    s = mix(mix(l.x, l.y, f.x), mix(l.z, l.w, f.x), f.y);
  } else {
    for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++)
      s += (q.z - uFolga > texture(shadowMap, q.xy + vec2(x, y) * shadowTexel).r) ? 0.0 : 1.0;
    s /= 9.0;
  }
  vec2 e = abs(q.xy - 0.5 - uSombraBorda.xy) * 2.0 * uSombraBorda.z; // distância até o foco, não até o centro do mapa (que anda aos saltos)
  return mix(s, 1.0, smoothstep(0.8, 1.0, max(e.x, e.y))); // some suave na borda da área com sombra
}

void main() {
  float m = floor(fragInf.x + 0.5);
  // névoa primeiro: o que ela já cobriu não paga material, luz nem sombra (a mesma conta do céu no horizonte)
  vec3 V = camPos - fragPos; float dist = length(V); V /= dist;
  float dn = dist * fogDensity, f = clamp(1.0 - exp(-dn * dn), 0.0, 1.0), cl = max(dot(-V, sunDir), 0.0); cl *= cl;
  vec3 nev = fogColor + sunCol * uClarao * cl * cl;
  if (f > 0.985 && m > 0.5) { finalColor = vec4(nev, (m > 25.5 && m < 26.5) || m > 30.5 ? 0.0 : 1.0); return; }
  vec2 uv = fragTexCoord;
  vec3 P = fragPos, N = normalize(fragNormal);
  vec3 vc = fragColor.rgb;
  vec3 vq = floor(vc * 255.0 + 0.5) / 255.0; // cor exata do vértice: a interpolada varia no último bit e o hash virava chuvisco
  vec2 wuv = max(fwidth(uv), vec2(1e-4));    // tamanho do pixel em metros da superfície
  vec3 c; vec3 emis = vec3(0.0); float refl = 0.0, brilho = 0.0, alfa = 1.0, asp = 0.85, metal = 0.0; // asp: aspereza (0 espelho, 1 giz) · brilho: força do reflexo do sol
  float est = hl(floor(vq.rg * 255.0 + 0.5) * 1.7 + 3.0);                      // estilo do prédio
  // textura da superfície: `tx` multiplica a cor pedida (média 1); `rug` = quanto do relevo dela vale no fim (0 em vidro, porta, tinta)
  vec3 ct = camadaDe(m, est, 0.0, uv, P, N); vec4 tx4 = texture(uMatCor, vec3(ct.xy, max(ct.z, 0.0))), rl = texture(uMatRel, vec3(ct.xy, max(ct.z, 0.0)));
  vec3 tx = ct.z < 0.0 ? vec3(1.0) : tx4.rgb * 2.0; float rug = ct.z < 0.0 ? 0.0 : 1.0;
  if (m < 0.5) {
    vec4 t = texture(texture0, fragTexCoord) * (fragInf.y < -0.5 ? vec4(1.0) : colDiffuse) * fragColor; // -1: peça de carro sem pintura
    if (t.a < 0.05) discard;
    c = t.rgb;
    if (uRecolor.w > 0.5) { // Nathan recolorido (porte do shader do RealHuman.js; limiares medidos em espaço linear)
      vec3 L = pow(c, vec3(2.2));
      float mx = max(L.r, max(L.g, L.b)), mn = min(L.r, min(L.g, L.b));
      float sat = mx > 0.0 ? (mx - mn) / mx : 0.0;
      float bright = smoothstep(0.22, 0.36, mx);
      float skin = step(L.b * 1.15, L.r) * step(0.15, sat) * step(0.1, mx);
      float blueish = step(L.r * 1.08, L.b) * (1.0 - bright);
      float whiteish = bright * step(L.r, L.b + 0.03);
      float shade = dot(L, vec3(0.333));
      vec3 r = mix(L, uPants * (0.55 + shade * 2.0), blueish * (1.0 - skin));
      r = mix(r, uShirt * (0.4 + shade * 1.3), whiteish * (1.0 - skin) * (1.0 - blueish));
      r = mix(r, min(L * uRecolor.xyz, vec3(1.0)), skin * (1.0 - blueish));
      c = pow(max(r, vec3(0.0)), vec3(1.0 / 2.2));
    }
    if (uRecolor.w < -0.5) { // roupa na cor da pessoa (render/Multidao::vestir): o brilho do tecido fica; pele, cabelo e sapato não mudam
      float ky = abs(fragCorpo.x) > 0.27 ? max(fragCorpo.y, 1.0) : fragCorpo.y, g = c.g / max(c.r, 0.01), bz = c.b / max(c.r, 0.01), pl = smoothstep(0.52, 0.58, g) * smoothstep(0.92, 0.84, g) * smoothstep(0.86, 0.74, bz) * smoothstep(0.10, 0.16, c.r);
      float cima = smoothstep(uRecolor.z, uRecolor.z + 0.015, ky), q = (1.0 - pl) * smoothstep(0.10, 0.13, ky) * (uRecolor.z < 0.86 ? smoothstep(1.435, 1.415, ky) : smoothstep(1.525, 1.500, ky)) * mix(uRecolor.y, uRecolor.x, cima);
      vec3 tom = mix(uPants, uShirt, cima); c = mix(c, min(tom * (0.12 + 1.15 * dot(c, vec3(0.30, 0.59, 0.11))), vec3(1.0)), q);
    }
    if (uEf.w > 0.5 && fragCorpo.y > 0.09 && dist < 16.0) { // roupa: dobras largas e finas, atravessadas no corpo; pele e cabelo ficam de fora
      vec3 k = fragCorpo; float g = c.g / max(c.r, 0.01), pele = step(0.16, c.r) * smoothstep(0.50, 0.58, g) * smoothstep(0.92, 0.86, g) * smoothstep(0.90, 0.82, c.b / max(c.r, 0.01));
      float forca = (1.0 - pele) * smoothstep(16.0, 9.0, dist) * smoothstep(1.46, 1.38, k.y) * (uEf.w > 1.5 ? 1.0 : 0.8);
      if (forca > 0.02) {
        float a = vnoise(vec2(k.x * 6.0 + k.z * 9.0 + 3.0, k.y * 15.0 + k.x * 11.0)), b = uEf.w > 1.5 ? vnoise(vec2(k.x * 13.0 - k.z * 11.0, k.y * 34.0 - k.x * 16.0 + 7.0)) : 0.5, h = (a * 0.72 + b * 0.28);
        vec3 px = dFdx(P), py = dFdy(P), u = cross(py, N), v = cross(N, px); float det = dot(px, u);
        N = normalize(abs(det) * N - sign(det) * (dFdx(h) * u + dFdy(h) * v) * (0.012 * forca)); c *= 1.0 + (h - 0.5) * 0.26 * forca; asp = 0.90;
      } else asp = mix(0.9, 0.55, pele);
    }
    if (fragInf.y < -1.5) emis = c * night * 0.9; // letreiro aceso
    else if (fragInf.y < -0.5 && vc.r > 0.06 && vc.r < 0.10 && vc.b < 0.10) { c *= 2.7; asp = 0.80; } // borracha do carro: cinza de pneu (ver render/FogLeve)
    else if (fragInf.y < -0.5) asp = max(vc.r, vc.g) < 0.10 ? 0.80 : 0.45; // carro: borracha fosca · plástico e estofado
  } else if (m < 7.5) {
    // ---------------- FACHADAS (porte do wallMaterial do JS, com esquadrias, venezianas e sacadas) ----------------
    float zn = m - 1.0, hTop = fragInf.y;
    vec2 cell = uv / 3.2, id = vec2(floor(cell.x), max(floor(cell.y), 0.0)), q = (cell - id) * 3.2, w = wuv; // q = metros dentro do módulo de 3,2 m
    float longe = clamp(max(w.x, w.y) * 1.2 - 0.3, 0.0, 1.0);               // módulo menor que uns pixels: detalhe some
    // de perto janela, porta e vitrine ficam recuadas na parede: quem anda na calçada vê a espessura dela
    float fundo = 1.0 - smoothstep(24.0, 42.0, dist); vec3 L = fundo > 0.0 ? paraDentro(V, N, P, uv) : vec3(0.0, 0.0, 1.0); vec2 rec = L.xy / L.z * fundo;
    float vg = floor(vq.g * 255.0 + 0.5), cheia = step(0.0, uv.x); // u negativo = parede cega (map/Fachada)
    float andar = step(3.2, uv.y) * step(uv.y, hTop - 0.7), tem = cheia * andar * step((id.y + 0.82) * 3.2, hTop - 0.4);
    if (ct.z > 19.5 && ct.z < 20.5) tx = mix(vec3(1.0), tx, 0.38); // reboco velho: mancha discreta (nas tintas fortes parecia sujeira de barro)
    c = vc * tx * (0.90 + 0.14 * vnoise(uv * 0.21 + vq.rb * 9.0)); // reboco
    c = mix(c, c * vec3(0.84, 0.80, 0.74), 0.55 * smoothstep(0.45, 0.85, vnoise(uv * vec2(0.9, 0.7) + vq.gb * 31.0)) * (smoothstep(1.6, 0.2, uv.y) + 0.5 * smoothstep(hTop - 1.4, hTop, uv.y))); // encardido junto do chão e do topo
    c *= 1.0 - 0.16 * smoothstep(0.5, 0.95, vnoise(vec2(uv.x * 1.3, uv.y * 0.12) + vq.gb * 7.0)) * smoothstep(hTop - 5.0, hTop, uv.y); // escorrido de chuva
    if (zn < 1.5) { // acabamento, sorteado pelo tom da parede: reboco · azulejo · pedra · tijolinho · duas cores · frisos
      float ac = hl(vq.rg * 255.0 * 0.83 + 41.0), alto = zn > 0.5 ? 3.2 : 1.45, fino = clamp(max(w.x, w.y) * 24.0 - 0.25, 0.0, 1.0), medio = clamp(max(w.x, w.y) * 9.0 - 0.3, 0.0, 1.0);
      if (ac > 0.40 && ac < 0.54) { // azulejo no pé da parede
        vec2 az = uv / 0.20, ci = floor(az), f2 = abs(fract(az) - 0.5); float des = step(f2.x + f2.y, 0.34), junta = 1.0 - step(max(f2.x, f2.y), 0.465), na = step(uv.y, alto);
        vec3 tom = mix(vec3(0.86, 0.87, 0.85), vc * vec3(0.52, 0.56, 0.66), mix(des, 0.42, medio)); c = mix(c, tom * (0.93 + 0.07 * hh(ci)) * (1.0 - 0.25 * junta * (1.0 - medio)), na); rug *= 1.0 - 0.8 * na;
      } else if (ac >= 0.54 && ac < 0.67) { // pedra em filetes
        vec2 pd = uv / vec2(0.34, 0.085); pd.x += 0.37 * floor(pd.y); float na = step(uv.y, alto), j = step(0.1, fract(pd.y)); c = mix(c, mix(vec3(0.50, 0.46, 0.40), vec3(0.72, 0.66, 0.56), mix(hh(floor(pd)), 0.5, fino)) * mix(0.55 + 0.45 * j, 0.95, fino) * (0.8 + 0.4 * tx.g), na);
      } else if (ac >= 0.67 && ac < 0.77) { // tijolinho à vista
        vec2 tj = uv / vec2(0.24, 0.075); tj.x += 0.5 * mod(floor(tj.y), 2.0); vec2 ft = fract(tj); float j = step(0.05, ft.x) * step(0.14, ft.y); c = mix(vec3(0.56, 0.51, 0.45), mix(vec3(0.43, 0.24, 0.18), vec3(0.55, 0.33, 0.24), mix(hh(floor(tj)), 0.5, fino)), mix(j, 0.82, fino)) * (0.88 + 0.24 * vnoise(uv * 0.4)) * (0.8 + 0.4 * tx.g);
      } else if (ac >= 0.77 && ac < 0.89) c *= mix(vec3(1.0), uv.y < 3.2 ? vec3(0.66, 0.60, 0.56) : vec3(1.05, 1.04, 1.0), 1.0); // térreo mais escuro que o resto
      else if (ac >= 0.89) c *= 1.0 - 0.22 * (1.0 - longe) * step(fract(uv.y / 0.40), 0.07); // reboco frisado
    }
    vec3 dentro = mix(vec3(0.05, 0.08, 0.11), vec3(0.30, 0.38, 0.46), hh(id + 3.1));
    vec3 aceso = vec3(0.0);
    float shop = 0.0, holy = 0.0, curtain = 0.0, win = 0.0;
    if (zn > 2.5 && zn < 3.5) { // tijolo aparente
      c = tx * vec3(0.44) * (0.80 + 0.26 * vnoise(uv * 0.33 + vq.rb * 5.0)) * (0.85 + 0.15 * vc.r);
    }
    if (zn > 5.5) { // muro: pedra, reboco com barra pintada ou bloco aparente, com rufo no topo
      if (est < 0.30) c = tx * vec3(0.53, 0.52, 0.50) * (0.82 + 0.3 * vnoise(uv * 0.5));
      else if (est > 0.72) { vec2 b = uv / vec2(0.40, 0.20); b.x += step(1.0, mod(b.y, 2.0)) * 0.5; c = tx * vec3(0.50, 0.49, 0.47) * (0.84 + 0.20 * hh(floor(b))); c *= 1.0 - 0.32 * (1.0 - faixa(fract(b.x) * 0.4, 0.012, 0.4, wuv.x) * faixa(fract(b.y) * 0.2, 0.012, 0.2, wuv.y)) * (1.0 - longe); }
      else c *= 1.0 - 0.34 * step(uv.y, 0.75);
      c *= 1.0 - 0.35 * step(hTop - 0.1, uv.y);
    } else if (zn > 3.5 && zn < 4.5) { // pele de vidro (Paço, escritórios)
      float mull = max(1.0 - faixa(mod(uv.x, 1.6), 0.05, 1.55, w.x) * cheia, 1.0 - faixa(q.y, 0.0, 2.75, w.y));
      vec3 gc = mix(vec3(0.08, 0.17, 0.21), vec3(0.30, 0.46, 0.54), hh(id + 5.3) * 0.5 + q.y * 0.12);
      c = mix(gc, vec3(0.24, 0.26, 0.28), mull);
      curtain = (1.0 - mull) * step(hh(id + 9.1), 0.6);
      refl = (1.0 - mull) * 0.55; brilho = (1.0 - mull); rug = 0.0;
    } else if (zn > 4.5) { // igreja: janelas altas de vitral
      float cx = mod(uv.x, 4.5);
      holy = step(1.6, cx) * step(cx, 2.9) * step(2.4, uv.y) * step(uv.y, 7.5 + 0.6 * (1.0 - abs(cx - 2.25) / 0.65));
      vec3 vit = mix(vec3(0.15, 0.2, 0.55), vec3(0.6, 0.12, 0.12), step(0.5, fract(uv.y * 1.3 + cx)));
      c = mix(c, vit, holy);
    } else {
      // janela com moldura, folhas e peitoril (três tamanhos conforme o prédio)
      vec4 J = est < 0.4 ? vec4(0.70, 2.50, 1.00, 2.55) : est < 0.7 ? vec4(0.90, 2.30, 0.12, 2.35) : vec4(0.45, 2.75, 1.05, 2.45); // x0 x1 y0 y1
      bool terreo = uv.y < 3.2; float grade = 0.0;
      if (terreo && zn < 0.5) { // casa: um vão por módulo: porta · janela · garagem (ou outra janela)
        float mo = mod(id.x, 3.0), lote = floor(id.x / 3.0), k = hl(vec2(lote, vg)), tg = step(0.45, k) * step(1.5, mo) * cheia, tp = step(mo, 0.5) * cheia;
        float cx = q.x + (mo < 0.5 ? 0.10 : 5.40);
        float porta = faixa(cx, 1.2, 2.15, w.x) * faixa(uv.y, 0.0, 2.15, w.y) * tp;
        float moldP = faixa(cx, 1.10, 2.25, w.x) * faixa(uv.y, 0.0, 2.25, w.y) * tp;
        float gar = faixa(cx, 5.6, 8.4, w.x) * faixa(uv.y, 0.0, 2.4, w.y) * tg;
        if (est > 0.35) c *= mix(vec3(1.0), vec3(0.62, 0.56, 0.52), faixa(uv.y, 0.0, 0.95, w.y)); // barra pintada
        c = mix(c, vec3(0.86, 0.84, 0.80), moldP);
        c = mix(c, mix(vec3(0.36, 0.20, 0.11), vec3(0.20, 0.27, 0.33), step(0.6, k)) * texture(uMatCor, vec3(uv * vec2(1.05, 0.45), 9.0)).rgb * 2.0, porta); rug *= 1.0 - max(moldP, gar);
        c = mix(c, vec3(0.60, 0.60, 0.58) * (0.78 + 0.22 * mix(smoothstep(0.0, 0.5, fract(uv.y * 5.0)), 0.8, longe)), gar);
        { // espessura da parede na porta (12 cm) e no portão (20 cm); almofadas e maçaneta na porta
          float dp = porta * (1.0 - faixa(cx + rec.x * 0.12, 1.2, 2.15, w.x) * step(uv.y + rec.y * 0.12, 2.15)), dg = gar * (1.0 - faixa(cx + rec.x * 0.20, 5.6, 8.4, w.x) * step(uv.y + rec.y * 0.20, 2.4));
          vec2 a = abs(vec2(mod(cx - 1.2, 0.475) - 0.2375, mod(uv.y - 0.12, 0.98) - 0.49)); float alm = step(a.x, 0.17) * step(a.y, 0.40);
          c *= 1.0 - porta * (1.0 - longe) * (0.22 * alm * (1.0 - step(a.x, 0.145) * step(a.y, 0.375)));
          c = mix(c, vec3(0.75, 0.70, 0.52), porta * step(length(vec2(cx - 2.05, uv.y - 1.05)), 0.03) * (1.0 - longe));
          c = mix(c, vc * (uv.y > 1.9 ? 0.42 : 0.72), max(dp, dg));
        }
        J = vec4(0.80, 2.40, 1.0, 2.2); id.y = -1.0; tem = cheia * (1.0 - tp) * (1.0 - tg); grade = tem;
      } else if (terreo && zn > 1.5) { // indústria: portão de enrolar
        float gate = faixa(q.x, 0.20, 3.00, w.x) * faixa(uv.y, 0.0, 2.9, w.y) * step(mod(id.x, 3.0), 0.5) * cheia;
        c = mix(c, vec3(0.5, 0.53, 0.56) * (0.80 + 0.20 * mix(smoothstep(0.0, 0.6, fract(uv.y * 5.0)), 0.8, longe)), gate);
      } else if (terreo) { // comércio: vitrine com mercadoria, porta de vidro e testeira colorida
        float lj = id.x, cx = q.x * 1.5625, sorte = hl(vec2(lj, 13.0 + vg)); w.x *= 1.5625; L.x *= 1.5625; // loja de um módulo (3,2 m), desenhada numa régua de 5
        shop = faixa(cx, 0.30, 4.70, w.x) * faixa(uv.y, 0.35, 2.45, w.y) * cheia;
        float fecha = step(sorte, 0.16);                              // loja fechada: porta de enrolar
        vec3 inside = vec3(0.13, 0.14, 0.15) + vec3(0.22, 0.18, 0.11) * hh(vec2(lj, 9.0));
        float prat = faixa(mod(uv.y - 0.4, 0.62), 0.0, 0.42, w.y) * step(cx, 3.3);         // de longe: prateleiras pintadas no vidro
        inside = mix(inside, vec3(0.25) + 0.55 * vec3(hh(vec2(floor(cx * 5.0), floor(uv.y / 0.62)) + lj), hh(vec2(floor(cx * 5.0), 3.0) + lj), hh(vec2(floor(cx * 5.0), 8.0) - lj)), prat * 0.55 * (1.0 - longe));
        if (fundo > 0.0 && shop > 0.0 && fecha < 0.5) { // de perto: a loja por dentro (raio contra as paredes de uma sala de 4,8 × 3,6 × 3 m)
          float tz = 3.6 / L.z, tx = (L.x > 0.0 ? 4.9 - cx : cx - 0.1) / max(abs(L.x), 1e-4), ty = (L.y > 0.0 ? 3.0 - uv.y : uv.y) / max(abs(L.y), 1e-4), t = min(tz, min(tx, ty));
          vec3 h = vec3(cx, uv.y, 0.0) + L * t; float k = lj + floor(est * 40.0), ramo = hh(vec2(k, 21.0));
          vec3 sala = t == ty ? (L.y > 0.0 ? mix(vec3(0.60), vec3(1.5, 1.45, 1.3), step(abs(mod(h.z, 1.6) - 0.8), 0.12) * step(abs(h.x - 2.5), 1.7)) : vec3(0.52, 0.50, 0.46) * (0.90 + 0.10 * hh(floor(h.xz * 2.0))))
                    : h.y > 2.3 ? vec3(0.76, 0.73, 0.67) : paredeLoja(t == tz ? h.xy : h.zy, k, ramo);
          if (t < tz && t != ty && h.z < 0.5) sala = vec3(0.66, 0.63, 0.58);
          vec2 bal = vec2(cx, uv.y) + L.xy * (1.5 / L.z);                                  // balcão a 1,5 m da entrada
          if (1.5 / L.z < t && bal.y < 0.95 && bal.x > 0.8 && bal.x < 2.9) sala = bal.y > 0.88 ? vec3(0.78, 0.76, 0.72) : mix(vec3(0.40, 0.27, 0.17), vec3(0.30, 0.33, 0.36), step(0.5, hh(vec2(k, 4.0)))) * 1.2;
          sala *= 0.92 - 0.09 * h.z; aceso = sala * 0.34 * fundo; inside = mix(inside, sala, fundo);  // lâmpadas ligadas também de dia
        }
        inside = mix(inside, vec3(0.52, 0.53, 0.54) * (0.74 + 0.26 * mix(smoothstep(0.0, 0.6, fract(uv.y * 8.0)), 0.8, longe)), fecha);
        float esq = 1.0 - faixa(abs(cx - 3.45), 0.035, 5.0, w.x);                          // montante entre vitrine e porta
        c = mix(c, vec3(0.30, 0.31, 0.33), faixa(cx, 0.22, 4.78, w.x) * faixa(uv.y, 0.0, 2.53, w.y) * cheia);
        c = mix(c, mix(inside, vec3(0.30, 0.31, 0.33), esq), shop); aceso *= shop * (1.0 - esq);
        float tk = sorte;
        vec3 awc = tk < 0.25 ? vec3(0.68, 0.12, 0.10) : tk < 0.5 ? vec3(0.10, 0.32, 0.62) : tk < 0.7 ? vec3(0.12, 0.45, 0.24) : tk < 0.85 ? vec3(0.88, 0.60, 0.10) : vec3(0.22, 0.22, 0.25);
        c = mix(c, awc * (0.9 + 0.1 * faixa(uv.y, 2.66, 3.06, w.y)), faixa(cx, 0.06, 4.94, w.x) * faixa(uv.y, 2.58, 3.14, w.y) * cheia);
        c *= 1.0 - 0.45 * smoothstep(1.9, 2.55, uv.y) * step(uv.y, 2.57) * cheia;                  // sombra da testeira
        shop *= 1.0 - fecha; refl = shop * 0.35; rug *= 1.0 - faixa(uv.y, 0.0, 3.14, w.y);
      }
      if (!terreo || zn < 0.5) {
        float mold = faixa(q.x, J.x - 0.09, J.y + 0.09, w.x) * faixa(q.y, J.z - 0.09, J.w + 0.09, w.y) * tem;
        float vao = faixa(q.x, J.x, J.y, w.x) * faixa(q.y, J.z, J.w, w.y) * tem;           // buraco na parede
        c = mix(c, c * 1.16 + 0.03, faixa(q.x, J.x - 0.14, J.y + 0.14, w.x) * faixa(q.y, J.z - 0.10, J.z, w.y) * tem); // peitoril
        q += rec * 0.16; win = vao * faixa(q.x, J.x, J.y, w.x) * faixa(q.y, J.z, J.w, w.y); // o vidro, 16 cm para dentro
        float meio = (J.x + J.y) * 0.5, ripa = 1.0 - faixa(abs(q.x - meio), 0.03, 5.0, w.x);
        vec3 glass = dentro * (0.55 + 0.45 * smoothstep(J.w, J.w - 0.45, q.y));            // sombra da verga
        float cort = step(0.55, hh(id + 11.3)) * step(abs(q.x - meio) * 2.0 / (J.y - J.x), 1.0) * step(0.45, abs(q.x - meio) * 2.0 / (J.y - J.x));
        glass = mix(glass, vec3(0.72, 0.68, 0.60) * 0.7, cort * 0.75);                     // cortina aberta dos lados
        if (est >= 0.4 && est < 0.7) glass = mix(glass, vec3(0.42, 0.28, 0.17) * (0.7 + 0.3 * mix(smoothstep(0.0, 0.5, fract(q.y * 11.0)), 0.8, longe)), step(0.35, hh(id + 21.7)) * step(meio, q.x)); // veneziana de madeira
        c = mix(c, est < 0.7 ? vec3(0.88, 0.87, 0.84) : vec3(0.26, 0.25, 0.25), mold);
        c = mix(c, vc * (q.y > J.w ? 0.40 : q.y < J.z ? 0.95 : 0.66), vao * (1.0 - win));  // espessura da parede
        c = mix(c, mix(glass, vec3(0.80, 0.80, 0.78) * (est < 0.7 ? 1.0 : 0.35), ripa), win);
        win *= 1.0 - ripa; q -= rec * 0.16;
        if (est >= 0.4 && est < 0.7 && !terreo) c = mix(c, vec3(0.15), tem * faixa(q.x, J.x - 0.1, J.y + 0.1, w.x) * faixa(q.y, 0.08, 1.02, w.y) * (1.0 - faixa(mod(q.x, 0.16), 0.03, 0.16, w.x)) * 0.92); // guarda-corpo
        if (grade > 0.5) c = mix(c, vec3(0.12), vao * 0.92 * max(1.0 - faixa(mod(q.x, 0.15), 0.022, 0.15, w.x), 1.0 - faixa(mod(q.y, 0.55), 0.03, 0.55, w.y))); // grade de ferro no térreo
        c *= 1.0 - 0.30 * faixa(q.x, J.x - 0.15, J.y + 0.15, w.x) * faixa(q.y, J.z - 0.24, J.z - 0.10, w.y) * tem; // sombra do peitoril
        refl = max(refl, win * 0.4); brilho = max(brilho, win * 0.6); rug *= 1.0 - mold;
      }
      c *= 1.0 - 0.22 * andar * faixa(q.y, 0.0, 0.10, w.y);                               // friso entre andares
      c *= 1.0 - 0.30 * (1.0 - step(0.35, uv.y));                                         // rodapé
    }
    if (zn < 3.5) c *= 1.0 - 0.22 * step(hTop - 0.45, uv.y); // platibanda no topo
    c *= 0.66 + 0.34 * smoothstep(-0.3, 2.6, uv.y);          // pé da parede mais escuro (oclusão)
    vec3 room = mix(vec3(1.0, 0.74, 0.42), vec3(0.72, 0.84, 1.0), step(0.75, hh(id + 7.7))) * step(hh(id + 2.3), 0.45) * (0.6 + 0.4 * hh(id + 1.9));
    if (hTop < -2.5) { room = vec3(1.0, 0.80, 0.52) * (0.42 + 0.30 * smoothstep(0.0, 2.9, q.y) + 0.10 * hh(id + 1.9)); curtain = 1.0 - max(1.0 - faixa(mod(uv.x, 1.6), 0.05, 1.55, w.x), 1.0 - faixa(q.y, 0.0, 2.75, w.y)); } // vidro de shopping (param -3): aceso por inteiro
    emis = (room * (win + curtain * 0.8) + (vec3(1.0, 0.82, 0.55) * 0.35 * (1.0 - fundo * 0.9) + c * (0.9 - 0.25 * fundo)) * shop * step(0.3, hh(vec2(id.x, 6.0))) + vec3(1.0, 0.75, 0.45) * holy * 0.5) * night * 0.95; emis += aceso * (1.0 - night);
  } else if (m < 8.5) { // CASCA de árvore
    c = vc * tx;
  } else if (m < 10.5) { // telha cerâmica: fiadas descendo a água do telhado
    c = vc * mix(vec3(dot(tx, vec3(0.333))), tx * vec3(0.78, 1.05, 1.3), 0.45) * (0.78 + 0.34 * vnoise(uv * 0.4)); // fiadas de capa e canal
    c = mix(c, c * vec3(0.55, 0.56, 0.50), 0.75 * smoothstep(0.58, 0.82, vnoise(uv * vec2(0.9, 0.35) + 4.0))); // limo
  } else if (m < 11.5) { // laje / zinco: manchas de chuva
    c = vc * tx * (0.72 + 0.32 * vnoise(P.xz * 0.35));
  } else if (m < 12.5) { // ASFALTO + faixas pintadas (uv.x = metros através da pista, uv.y = metros ao longo)
    float w = fragColor.a * 25.5 + 0.01;
    float pr = floor(fragInf.y + 0.5), fl = mod(pr, 16.0), len = floor(pr / 16.0); // arredonda: interpolado, o inteiro vem 1e-4 a menos em metade dos pixels (faixa em pontinhos)
    float flag = mod(fl, 4.0), crossA = step(0.5, mod(floor(fl / 4.0), 2.0)), crossB = step(0.5, floor(fl / 8.0));
    float gr = vnoise(P.xz * 0.6), fino = 1.0 - clamp(max(wuv.x, wuv.y) * 9.0 - 0.3, 0.0, 1.0);
    c = vec3(0.285, 0.285, 0.29) * (0.80 + 0.26 * gr) * mix(vec3(1.0), tx, 0.85);
    float rem = smoothstep(0.62, 0.66, vnoise(P.xz * 0.09)); // remendos do asfalto, com borda
    c *= 1.0 - 0.20 * rem;
    float trinca = abs(vnoise(P.xz * 0.9 + 3.0) - 0.5) * 2.0;
    c *= 1.0 - 0.35 * (1.0 - smoothstep(0.0, 0.035, trinca)) * fino * step(0.45, vnoise(P.xz * 0.13 + 9.0)); // trincas
    float trilha = abs(abs(uv.x - w * 0.5) - w * 0.25);
    c *= 0.93 + 0.10 * smoothstep(0.3, 1.1, abs(trilha - 0.75));                 // marca dos pneus em cada faixa
    float wear = mix(1.0, 0.35 + 0.65 * smoothstep(0.22, 0.5, vnoise(P.xz * 6.0) * 0.6 + vnoise(P.xz * 1.1) * 0.4), 0.8); // tinta gasta
    refl = 0.10; brilho = 0.18; asp = 0.72 + 0.16 * vnoise(P.xz * 0.7 + 3.0);
    float a = uv.x / w, d = abs(a - 0.5);
    if (flag > 0.5) {
      float cc = 0.0, lane = 0.0;
      if (flag > 2.5) lane = aas(d * w, 0.07) * aas(0.5, fract(uv.y / 6.0)); // mão única: só a divisória branca tracejada
      else if (flag > 1.5) {
        cc = aas(abs(d * w - 0.12), 0.06);                                  // eixo amarelo duplo contínuo
        lane = aas(abs(d - 0.25) * w, 0.07) * aas(0.5, fract(uv.y / 6.0)); // divisória branca tracejada (14 cm de largura)
      } else cc = aas(d * w, 0.07) * aas(0.45, fract(uv.y / 8.0));         // eixo amarelo tracejado
      float e = aas(w * 0.5 - 0.35, d * w) * aas(d * w, w * 0.5 - 0.22);   // bordas brancas contínuas
      float zebra = 0.0, zone = crossA * aas(4.6, uv.y) * aas(uv.y, 7.4) + crossB * aas(len - 7.4, uv.y) * aas(uv.y, len - 4.6); // zebra fora da rua que cruza
      zebra = clamp(zone, 0.0, 1.0) * aas(0.5, fract(uv.x / 0.9)) * aas(0.35, uv.x) * aas(uv.x, w - 0.35);
      cc *= 1.0 - clamp(zone, 0.0, 1.0); lane *= 1.0 - clamp(zone, 0.0, 1.0);
      c = mix(c, vec3(0.85, 0.62, 0.08), cc * wear);
      c = mix(c, vec3(0.84), max(max(e, lane), zebra) * wear);
    }
  } else if (m < 13.5) { // CALÇADA: placas de concreto; no Centro, mosaico português em ondas
    vec2 g = fract(P.xz / 1.2);
    float junta = aas(0.96, max(g.x, g.y));
    c = vec3(0.56, 0.55, 0.52) * tx * (0.84 + 0.18 * hh(floor(P.xz / 1.2))) * (1.0 - 0.25 * junta) * (0.92 + 0.08 * vnoise(P.xz * 3.0));
    float mch = vnoise(P.xz * 0.55 + 9.0); c *= 0.90 + 0.16 * mch; c = mix(c, vec3(0.27, 0.31, 0.14), junta * smoothstep(0.62, 0.80, mch) * 0.75); // manchas e mato nas juntas
    float centro2 = 1.0 - smoothstep(700.0, 900.0, distance(P.xz, centro));
    float stone = 0.82 + hh(floor(P.xz * 9.0)) * 0.18;
    float wx = (P.x + sin(P.z * 1.7) * 0.45) * 0.85, wave = mix(aas(0.62, fract(wx)), 0.38, clamp(fwidth(wx) * 2.2 - 0.25, 0.0, 1.0)); // ondas de ~1,2 m; de longe viram um cinza só, sem chuvisco
    c = mix(c, mix(vec3(0.62, 0.60, 0.56), vec3(0.17, 0.17, 0.18), wave) * stone * (0.88 + 0.14 * mch), centro2);
  } else if (m < 14.5) { // GRAMA; perto dos prédios (alfa baixo, ver ChunkBuilder::urbanizar) vira quintal de cimento e terra
    float n1 = vnoise(P.xz * 0.045), n2 = vnoise(P.xz * 0.6), n3 = vnoise(P.xz * 5.0), pert = 1.0 - clamp(max(wuv.x, length(fwidth(P.xz))) * 3.0 - 0.2, 0.0, 1.0);
    c = vc * vec3(0.86, 1.02, 0.84) * (0.74 + 0.34 * n1) * (0.88 + 0.20 * n2) * mix(vec3(dot(tx, vec3(0.333))), tx, 0.35);
    c = mix(c, vec3(0.45, 0.44, 0.27), smoothstep(0.62, 0.9, vnoise(P.xz * 0.02 + 7.0)) * 0.36); // capim seco
    float urb = 1.0 - fragColor.a;
    if (urb > 0.01) {
      float k = smoothstep(0.30, 0.55, urb + (n2 - 0.5) * 0.35);
      vec2 pl = P.xz / 2.4; float junta = 1.0 - faixa(fract(pl.x) * 2.4, 0.03, 2.4, wuv.x + 0.02) * faixa(fract(pl.y) * 2.4, 0.03, 2.4, wuv.x + 0.02);
      vec3 cim = vec3(0.47, 0.46, 0.44) * (0.80 + 0.22 * n2) * (0.93 + 0.10 * hh(floor(pl))) * (1.0 - 0.22 * junta * pert);
      cim *= texture(uMatCor, vec3(P.xz * 0.45, 2.0)).rgb * 2.0;
      vec3 terra = vec3(0.44) * texture(uMatCor, vec3(P.xz * 0.5, 8.0)).rgb * 2.0 * (0.80 + 0.30 * n2); rug *= 1.0 - 0.75 * k;
      vec3 ch = mix(cim, terra, smoothstep(0.70, 0.80, vnoise(P.xz * 0.06 + 21.0)));
      ch = mix(ch, c, smoothstep(0.65, 0.68, vnoise(P.xz * 0.17 + 4.0) + (n3 - 0.5) * 0.14 * pert));               // canteiros com mato
      c = mix(c, ch, k);
    }
  } else if (m < 15.5) { // ÁGUA (render/Agua): a cor do corpo recebe a luz; o que ela reflete, não
    vec3 n; c = aguaCor(P, V, dist, fragInf.y, skyRefl, fogColor, uChuva, emis, n); N = vec3(0.0, 1.0, 0.0);
  } else if (m < 16.5) { // TRILHO: brita, dormentes e dois trilhos
    float a = uv.x / max(fragColor.a * 25.5, 0.5);
    c = vec3(0.42, 0.38, 0.34) * tx;
    float sleeper = step(0.62, fract(uv.y / 0.6)) * step(abs(a - 0.5), 0.36);
    c = mix(c, vec3(0.32, 0.24, 0.18), sleeper);
    float rail = step(abs(abs(a - 0.5) - 0.16), 0.025);
    c = mix(c, vec3(0.55, 0.55, 0.58), rail);
  } else if (m < 17.5) { // luminária do poste: acende à noite
    c = vc; emis = vec3(1.0, 0.86, 0.6) * night * 1.6;
  } else if (m < 18.5) { // meio-fio
    c = vec3(0.70, 0.69, 0.66) * tx * (1.0 - 0.35 * smoothstep(0.62, 0.8, vnoise(P.xz * 1.7)));
  } else if (m < 20.5) { // INTERIOR (19) e lâmpada do teto (20): cor do vértice
    c = vc; if (m < 19.5 && fragInf.y > 0.5) c *= texture(texture0, uv).rgb;
  } else if (m < 21.5) { // FOLHAGEM: tufos de folhas claros e escuros, borda recortada
    float f1 = vnoise(vec2(P.x + P.y * 0.7, P.z - P.y * 0.6) * 3.1), f2 = vnoise(vec2(P.x - P.y, P.z + P.y * 0.8) * 8.5);
    float folha = f1 * 0.55 + f2 * 0.45, beira = abs(dot(N, V));
    if (beira < 0.42 && folha > beira * 1.5 + 0.16) discard;   // silhueta de folhas, não de bola
    c = vc * mix(vec3(dot(tx, vec3(0.333))), tx, 0.35) * (0.62 + 0.55 * f1);
    N = normalize(N + vec3(f1 - 0.5, f2 - 0.3, folha - 0.5) * 0.5);
    asp = 0.52; emis = c * sunCol * 0.18 * pow(max(dot(-V, sunDir), 0.0), 3.0); // sol passando pela copa
  } else if (m < 22.5) { // LATARIA: verniz com reflexo do céu e do sol
    if (fragInf.y > 0.5 && vc.r < 0.32) vc = mix(vc, vec3(0.86), smoothstep(1.8, 4.2, dist)); // junta das portas: menor que um pixel, virava pontinhos
    c = vc * mix(vec3(1.0), colDiffuse.rgb, clamp(fragInf.y, 0.0, 1.0)); refl = 0.42; brilho = 1.0; asp = 0.38; if (fragInf.y < -0.5) { metal = 1.0; asp = vc.b > 0.62 ? 0.10 : 0.42; } // cor da pintura: uma malha para todas as cores
  } else if (m < 23.5) { // VIDRO de carro
    c = vc * 0.7; refl = 0.75; brilho = 1.0;
  } else if (m < 24.5) { // FAROL
    c = vc; emis = vec3(1.0, 0.95, 0.8) * night * 1.4;
  } else if (m < 25.5) { // LANTERNA: posição à noite, forte no freio
    c = vc; emis = vec3(0.9, 0.06, 0.05) * (night * 0.7 + uLuzes.x * 1.3);
  } else if (m < 26.5) { // VIDRO transparente (carros de perto): escuro de frente, espelha o céu de lado
    c = vc * 0.5; refl = 0.75; brilho = 1.0; alfa = 0.34 + 0.56 * pow(1.0 - abs(dot(V, N)), 2.5);
  } else if (m < 27.5) { // PAINEL de concreto: placas de 1,5 m, junta funda e as diagonais em "V" da fachada
    vec2 q = mod(uv, 1.5); vec2 e = min(q, 1.5 - q); float w = max(wuv.x, wuv.y), lisa = step(0.5, fragInf.y); // param > 0: placa lisa e clara dos shoppings, sem o "V"
    float junta = 1.0 - faixa(q.x, 0.012, 1.488, wuv.x) * faixa(q.y, 0.012, 1.488, wuv.y);
    vec2 g = mod(uv, vec2(12.0, 6.0)); float dv = (g.y - abs(g.x - 6.0)) * 0.7071, diag = faixa(dv, -0.03, 0.03, w);
    vec2 id = floor(uv / 1.5);
    c = vc * tx * (0.93 + 0.07 * hh(id + 3.0)) * (0.94 + 0.08 * vnoise(uv * 0.33));
    c *= 1.0 - 0.13 * smoothstep(0.45, 0.9, vnoise(vec2(uv.x * 2.1, uv.y * 0.16))) * smoothstep(0.0, 1.3, e.y + 0.4); // escorrido de chuva
    c *= (1.0 - (0.55 - 0.33 * lisa) * junta) * (1.0 - 0.42 * diag * (1.0 - lisa));
    c = mix(c, vc * (0.95 + 0.05 * hh(id + 3.0)) * (0.90 + 0.10 * smoothstep(0.0, 2.5, uv.y)), 0.72 * lisa * (1.0 - junta * 0.4));
    float perto = 1.0 - smoothstep(18.0, 45.0, dist);
    if (perto > 0.0) { // chanfro: a luz pega na quina de cada placa e do sulco
      vec3 T = normalize(cross(vec3(0.0, 1.0, 0.0), N)); vec2 b = smoothstep(vec2(0.05), vec2(0.012), e) * sign(q - 0.75);
      float bd = smoothstep(0.09, 0.03, abs(dv)) * sign(dv) * (1.0 - lisa);
      N = normalize(N + (T * (b.x - bd * 0.5 * sign(6.0 - g.x)) + vec3(0.0, 1.0, 0.0) * (b.y - bd * 0.5)) * 0.45 * perto);
    }
    refl = 0.05;
  } else if (m < 28.5) { // VERDE: jardim vertical e sebe, folha por folha (três camadas; a mais alta cobre as outras)
    float px = max(wuv.x, wuv.y), longe = smoothstep(0.018, 0.075, px), alto = -1.0; vec3 fc = vec3(0.10, 0.15, 0.05); vec2 inc = vec2(0.0);
    float mancha = vnoise(uv * 0.9), larga = vnoise(uv * 3.7);
    if (longe < 1.0) for (int k = 0; k < 3; k++) {
      float fk = float(k); vec2 p = mat2(0.82 - 0.41 * fk, 0.57 + 0.34 * fk, -0.57 - 0.34 * fk, 0.82 - 0.41 * fk) * uv * (8.5 + 2.0 * fk) + vec2(fk * 3.7, fk * 1.9), id = floor(p), q = p - id - 0.5;
      float h1 = hh(id + fk * 17.0), h2 = hh(id.yx + fk * 5.0 + 2.0), a = h1 * 6.2832; vec2 r = vec2(cos(a) * q.x - sin(a) * q.y, sin(a) * q.x + cos(a) * q.y);
      float corpo = 0.34 * (1.0 - 4.2 * r.x * r.x) - abs(r.y); // contorno da folha
      if (corpo > 0.0 && h2 + fk * 0.25 > alto) {
        alto = h2 + fk * 0.25; float nerv = 1.0 - 0.28 * smoothstep(0.035, 0.0, abs(r.y));
        fc = mix(vec3(0.16, 0.26, 0.07), mix(vec3(0.33, 0.45, 0.12), vec3(0.55, 0.60, 0.25), step(0.72, h1)), h2) * (0.72 + 0.5 * smoothstep(0.0, 0.16, corpo)) * nerv;
        inc = vec2(h1 - 0.5, h2 - 0.35) + vec2(0.0, r.y * 1.2);
      }
    }
    fc = mix(fc, vec3(0.25, 0.34, 0.11) * (0.72 + 0.5 * larga), longe);
    c = fc * vc * 1.45 * (0.72 + 0.5 * mancha) * (0.86 + 0.28 * larga);
    vec3 T = normalize(abs(N.y) > 0.7 ? vec3(1.0, 0.0, 0.0) : cross(vec3(0.0, 1.0, 0.0), N));
    N = normalize(N + (T * inc.x + cross(N, T) * inc.y) * 1.1 * (1.0 - longe));
    emis = c * sunCol * 0.10 * pow(max(dot(-V, sunDir), 0.0), 2.0); brilho = 0.05 * (1.0 - longe) * step(0.0, alto); refl = 0.02;
  } else if (m < 29.5) { // PEDRA assentada: fiadas de altura fixa, pedras de largura variada, junta funda
    c = tx * vec3(0.55, 0.54, 0.52) * (0.82 + 0.3 * vnoise(uv * 0.5));
  } else if (m < 30.5) { // PISO POLIDO: porcelanato de 1 m que espelha as linhas de luz do teto
    vec2 q = fract(uv); float junta = 1.0 - faixa(q.x, 0.004, 0.996, wuv.x) * faixa(q.y, 0.004, 0.996, wuv.y);
    c = vc * (0.95 + 0.05 * hh(floor(uv))) * (0.96 + 0.05 * vnoise(uv * 5.0)) * (1.0 - 0.28 * junta);
    vec3 R = reflect(-V, N); float fr = 0.10 + 0.70 * pow(1.0 - max(dot(V, N), 0.0), 4.0);
    mat2 J = mat2(dFdx(uv), dFdy(uv)) * inverse(mat2(dFdx(P.xz), dFdy(P.xz)) + mat2(1e-7, 0.0, 0.0, 1e-7)); // mundo → metros do piso
    vec2 t = uv + J * (R.xz / max(R.y, 0.05)) * fragInf.y; float borrao = 0.12 + dist * 0.012;
    float linha = smoothstep(0.17 + borrao, 0.17 - borrao * 0.5, abs(mod(t.x, 4.0) - 2.0)) * smoothstep(3.0, 2.6, abs(mod(t.y, 7.0) - 3.5));
    emis = mix(vec3(0.30, 0.30, 0.31), vec3(1.0, 0.97, 0.9), linha) * fr; c *= 1.0 - fr;
  } else if (m > 31.5) { // PEDREIRA: a cor do vértice diz se é rocha, terra ou chão queimado; camadas largas e poeira nas bancadas
    c = vc * tx * (0.82 + 0.30 * vnoise(vec2(P.x * 0.05 + P.z * 0.04, P.y * 0.55))) * (0.90 + 0.18 * vnoise(P.xz * 0.23)); asp = 0.94;
  } else { // VITRINE: transparente de frente; de lado espelha o céu, o chão e o contorno dos prédios do outro lado da rua
    vec3 R = reflect(-V, N); float fr = 0.07 + 0.80 * pow(1.0 - abs(dot(V, N)), 3.0), predios = contorno(R);
    vec3 ref = R.y < 0.0 ? ambGround * 0.35 : mix(uEf.x > 0.5 ? ceuEm(R, 0.0) : mix(fogColor, skyRefl, clamp(R.y * 1.6, 0.0, 1.0)), fogColor * vec3(0.50, 0.49, 0.50), predios * 0.85);
    float gl = pow(max(dot(R, sunDir), 0.0), 420.0);
    finalColor = vec4(mix((ref * fr + vc * 0.05) / (fr + 0.05) + sunCol * gl * 2.0 * (1.0 - night), nev, f), clamp(fr + 0.05 + gl, 0.0, 0.95)); return;
  }
  if (m > 8.5 && m < 11.5) asp = 0.74; // telha e laje
  if (m < 0.5) { float pt = floor((fragInf.x - m) * 20.0 + 0.5); if (pt > 8.5) emis = vc * 0.75; else if (pt > 6.5) emis = vec3(1.0, 0.45, 0.04) * 1.2 * (pt < 7.5 ? uLuzes.y : uLuzes.z); } // setas

  // ---------------- relevo fino e água da chuva ----------------
  float longeD = 1.0 - smoothstep(30.0, 60.0, dist), poca = 0.0;
  if (m > 27.5 && m < 28.5) rug = 0.0; // o jardim vertical tem folhas próprias
  if (rug > 0.0 && longeD > 0.0) { c *= mix(1.0, rl.b, rug * 0.8 * longeD); N = inclina(N, P, ct.xy, rl.rg * 2.0 - 1.0, rug * longeD * 0.9); }
  if (uMolhado > 0.0 && (m < 18.5 || m > 20.5)) {
    float cima = smoothstep(0.35, 0.9, N.y);
    if (m > 11.5 && m < 13.5) { // rua e calçada: escurecem, espelham o céu e juntam poças
      poca = smoothstep(0.60, 0.74, vnoise(P.xz * 0.21 + 5.0) * 0.72 + vnoise(P.xz * 1.3) * 0.28) * smoothstep(0.35, 0.9, uMolhado) * (m < 12.5 ? 1.0 : 0.55);
      c *= mix(1.0, 0.56, uMolhado); c = mix(c, c * 0.55, poca);
      N = normalize(mix(N, vec3(0.0, 1.0, 0.0), poca * 0.95));
      if (poca > 0.05 && uChuva > 0.05 && dist < 28.0) { // anéis dos pingos na poça
        vec2 g = P.xz * 3.2, id = floor(g), q = fract(g) - 0.5; float h1 = hh(id), fase = fract(time * (1.1 + h1) + h1 * 7.0), rr = length(q);
        float onda = sin((rr - fase * 0.5) * 42.0) * smoothstep(0.09, 0.0, abs(rr - fase * 0.5)) * (1.0 - fase) * step(h1, 0.25 + 0.75 * uChuva);
        N = normalize(N + vec3(q.x, 0.0, q.y) / (rr + 0.02) * onda * 0.35);
      }
      refl = mix(refl, 0.42 + 0.45 * poca, uMolhado); brilho = mix(brilho, 0.35, uMolhado);
    } else if (m < 21.5) c *= 1.0 - 0.26 * uMolhado * cima;
  }
  // ---------------- LUZ: sol (com sombra) + céu/chão ----------------
  float nd = max(dot(N, sunDir), 0.0), sh = nd <= 0.0 ? 0.0 : shadowOn > 0.5 ? sombra(P, N) : 1.0; // de costas para o sol já não recebe luz
  vec3 amb = max(uSH[0] + uSH[1] * N.x + uSH[2] * N.y + uSH[3] * N.z, 0.0); // luz do céu (render/Ambiente)
  vec3 luz = amb * (1.0 + 0.6 * (1.0 - sh) * (1.0 - night)) + sunCol * nd * sh; // de dia a sombra recebe luz rebatida da rua
  if (night > 0.01) luz += luzesDaNoite(P, N) * night;
  vec3 col = c * luz + emis;
  if ((m > 18.5 && m < 20.5) || (m > 29.5 && m < 30.5)) { // dentro dos prédios: luz branca-quente das lâmpadas, de cima, sem sol nem sombra do telhado
    col = m > 29.5 ? c * 0.96 + emis : m > 19.5 ? c * 1.35 : c * (vec3(1.0, 0.97, 0.9) * (0.72 + 0.28 * (N.y * 0.5 + 0.5)));
  }
  if (uMolhado > 0.0 && night > 0.05 && m > 11.5 && m < 13.5) col += luzNoMolhado(P, N, V, mix(26.0, 90.0, poca)) * (uMolhado * night * (0.30 + 0.55 * poca));
  if (uEf.y > 0.5 && (m < 14.5 || (m > 15.5 && m < 18.5) || m > 20.5) && m < 29.5) { // MATERIAIS: a luz soma ao quadrado, perto de como os olhos (e a câmera) somam
    float nv = clamp(dot(N, V), 0.001, 1.0), sol = sh * (1.0 - 0.8 * night) * (1.0 - 0.92 * uChuva), molha = uMolhado * smoothstep(0.35, 0.9, N.y); vec3 R = reflect(-V, N), q = col * col, sc = sunCol * sunCol;
    if (m > 21.5 && m < 26.5 && (m < 23.5 || m > 25.5)) { // carro: tinta com metal moído, verniz por cima; cromo; vidro
      vec3 rua = mix(ambGround * 0.42, fogColor * 0.5, 0.25);
      vec3 lim = mix(rua, mix(ceuEm(R, metal > 0.5 ? asp : 0.02), fogColor * vec3(0.46, 0.45, 0.46), 0.75 * contorno(R)), smoothstep(-0.04, 0.05, R.y));
      if (metal > 0.5) { vec2 e = reflete(asp, nv); vec3 f0 = c * c * 1.25; q = q * 0.5 + lim * lim * (f0 * e.x + e.y) * 0.9 + sc * f0 * (brilhoSol(N, V, asp) * sol) + emis * emis; }
      else {
        float fr = 0.05 + 0.95 * pow(1.0 - nv, 5.0); vec3 baixo = ceuEm(R, 0.55); // a tinta por baixo do verniz: reflexo largo, na cor dela
        if (m < 22.5) { vec2 e = reflete(0.42, nv); vec3 f0 = c * c * 0.55 + 0.02; q = q * 0.74 + baixo * baixo * smoothstep(-0.3, 0.3, R.y) * f0 * e.x * 0.9 + sc * f0 * (brilhoSol(N, V, 0.40) * sol); }
        else fr = 0.08 + 0.92 * pow(1.0 - nv, 5.0);
        q = q * (1.0 - fr) + lim * lim * fr * (m < 22.5 ? 1.5 : 1.9) + sc * (min(brilhoSol(N, V, 0.09), 24.0) * 0.05 * sol);
      }
    } else {
      if (refl > 0.0) { // janela e rua molhada: espelho limpo
        float fr = pow(1.0 - nv, 3.0), chao = m > 11.5 && m < 13.5 ? 1.0 : 0.0; if (chao > 0.5) { R.y = abs(R.y); asp = mix(asp, mix(0.34, 0.06, poca), uMolhado); }
        vec3 ceu = ceuEm(R, chao > 0.5 ? asp : 0.06); if (m < 7.5) { ceu = mix(ceu, fogColor * vec3(0.50, 0.49, 0.50), 0.7 * contorno(R) * step(0.0, R.y)); asp = mix(asp, 0.10, brilho); }
        q = mix(q, ceu * ceu, refl * (0.25 + 0.75 * fr) * (chao > 0.5 ? uMolhado : 1.0));
      } else if (m > 13.5) asp = mix(asp, 0.40, molha * 0.6); // telhado, folha e meio-fio molhados
      if (uEf.y > 1.5 && dist < 45.0) { vec2 e = reflete(asp, nv); vec3 b = ceuEm(R, asp); q += b * b * ((0.04 * e.x + e.y) * smoothstep(-0.2, 0.3, R.y) * smoothstep(45.0, 30.0, dist)); } // todo material espelha um pouco de lado
      if (sol > 0.0) q += sc * (brilhoSol(N, V, asp) * 0.045 * sol);
    }
    col = sqrt(q);
  } else if (refl > 0.0) {
    float fr = pow(1.0 - max(dot(V, N), 0.0), 3.0);
    vec3 R = reflect(-V, N);
    vec3 ceu = ceuEm(R, m > 11.5 && m < 13.5 ? mix(0.45, 0.02, poca) : 0.1);
    if (m > 21.5 && m < 26.5) { // carro: verniz espelha o céu, o contorno dos prédios e a rua embaixo, com a linha do horizonte marcada
      vec3 rua = mix(ambGround * 0.42, fogColor * 0.5, 0.25), alto = mix(uEf.x > 0.5 ? ceuEm(R, 0.05) : mix(fogColor, skyRefl, clamp(R.y * 1.9, 0.0, 1.0)), fogColor * vec3(0.46, 0.45, 0.46), 0.75 * contorno(R));
      ceu = mix(rua, alto, smoothstep(-0.04, 0.05, R.y)); fr = 0.12 + 0.88 * fr;
      col += sunCol * (sh * brilho * 1.4 * pow(max(dot(R, sunDir), 0.0), 700.0) * (1.0 - night)); // ponto de sol nítido, por cima do espalhado
    }
    if (m < 7.5) ceu = mix(ceu, fogColor * vec3(0.50, 0.49, 0.50), 0.7 * contorno(R) * step(0.0, R.y)); // janela reflete a rua
    col = mix(col, ceu, refl * (0.25 + 0.75 * fr));
    if (brilho > 0.0) col += sunCol * (brilho * sh * pow(max(dot(R, sunDir), 0.0), m > 11.5 && m < 12.5 ? 14.0 : 90.0) * (1.0 - 0.75 * night));
  }
  col = min(col, 0.78 + 0.22 * (1.0 - exp(-max(col - 0.78, 0.0) * 3.0))); // ombro suave: os claros não estouram
  if (uEf.z > 0.5 && m > 11.5 && m < 13.5) { // marca para o reflexo da cena (render/Reflexo): quanto este ponto molhado espelha
    float fr = 1.0 - max(dot(V, vec3(0.0, 1.0, 0.0)), 0.0); fr *= fr * fr; alfa = 1.0 - 0.5 * uMolhado * mix(0.42, 0.95, poca) * (0.30 + 0.70 * fr) * (1.0 - f);
  }
  if (uEf.z > 0.5 && m > 14.5 && m < 15.5) { float fr = 1.0 - max(dot(V, vec3(0.0, 1.0, 0.0)), 0.0); alfa = 1.0 - 0.5 * (0.03 + 0.80 * fr * fr * fr * fr) * (1.0 - f); } // e a água, sempre
  finalColor = vec4(mix(col, nev, f), m < 0.5 ? fragColor.a * colDiffuse.a : alfa);
})";

/** Shader mínimo do mapa de sombra (só profundidade). */
inline const char *VS_DEPTH = R"(#version 330
in vec3 vertexPosition; uniform mat4 mvp;
void main() { gl_Position = mvp * vec4(vertexPosition, 1.0); })";
inline const char *FS_DEPTH = R"(#version 330
out vec4 finalColor; void main() { finalColor = vec4(1.0); })";

/** Shader por qualidade: SIMPLES (Baixo) e MEDIO são o FogLeve, o primeiro sem o desenho miúdo das fachadas e do asfalto; COMPLETO = Alto e Ultra. */
enum Nivel { SIMPLES, MEDIO, COMPLETO };
struct State {
  Shader sh{}, depth{};
  Nivel feito = COMPLETO; float centro[2] = {0, 0};
  int locCam = -1, locTela = -1, locFogCol = -1, locDensity = -1, locSun = -1, locSunCol = -1, locAmbGround = -1, locSkyRefl = -1;
  int locNight = -1, locTime = -1, locCentro = -1, locLightVP = -1, locShadowMap = -1, locShadowOn = -1, locTexel = -1, locSombraLeve = -1, locSombraBorda = -1, locFolga = -1, locPenumbra = -1;
  int locLuz = -1, locNLuz = -1, locFarol = -1, locFarolDir = -1, locClarao = -1;
  int locRecolor = -1, locShirt = -1, locPants = -1;
  // esqueleto na GPU: o raylib acha estes locais sozinho, mas eles ficam FORA de sh.locs (senão o Nathan, que usa
  // este shader com animação na CPU, deixaria de ser animado); a Multidao usa uma cópia dos locs com eles
  int locMolhado = -1, locChuva = -1, locNado = -1;
  int locSH = -1, locAmbMapa = -1, locEf = -1;
  int locSkin = -1, locBoneIds = -1, locBoneWeights = -1, locBoneMatrices = -1;
};
/** Fragmento com o trecho das texturas de material e o da água nos lugares marcados. */
inline std::string fonteFrag(const char *src) { std::string t = Glsl::fonte(src); const std::string marca = "//MATERIAIS"; t.replace(t.find(marca), marca.size(), Materiais::GLSL); const std::string agua = "//AGUA"; return t.replace(t.find(agua), agua.size(), Agua::GLSL); }
inline Nivel nivel(int qualidade) { return qualidade <= 0 ? SIMPLES : qualidade == 1 ? MEDIO : COMPLETO; }
inline std::string fragDe(Nivel n) { if (n == COMPLETO) return fonteFrag(FS); std::string t = fonteFrag(FS_LEVE); if (n == SIMPLES) t.insert(t.find("in vec"), "#define SIMPLES 1\n"); return t; }
inline std::string fonteLeve(const char *src) { std::string t = Glsl::fonte(src); t.insert(t.find("in vec"), "#define LEVE 1\n"); return t; }
/** Refaz a tabela de locais (mudam quando o programa é religado) e os valores fixos. */
inline void locais(State &s) {
  auto L = [&](const char *n) { return GetShaderLocation(s.sh, n); };
  s.sh.locs[SHADER_LOC_MATRIX_MVP] = L("mvp"); s.sh.locs[SHADER_LOC_COLOR_DIFFUSE] = L("colDiffuse"); s.sh.locs[SHADER_LOC_MAP_DIFFUSE] = L("texture0");
  s.sh.locs[SHADER_LOC_MATRIX_MODEL] = L("matModel");
  s.sh.locs[SHADER_LOC_VERTEX_TEXCOORD02] = GetShaderLocationAttrib(s.sh, "vertexTexCoord2");
  s.sh.locs[SHADER_LOC_VERTEX_NORMAL] = GetShaderLocationAttrib(s.sh, "vertexNormal");
  s.locCam = L("camPos"); s.locFogCol = L("fogColor"); s.locDensity = L("fogDensity");
  s.locTela = L("uTela"); s.locSun = L("sunDir"); s.locSunCol = L("sunCol"); s.locAmbGround = L("ambGround"); s.locSkyRefl = L("skyRefl");
  s.locNight = L("night"); s.locTime = L("time"); s.locCentro = L("centro");
  s.locLightVP = L("lightVP"); s.locShadowMap = L("shadowMap"); s.locShadowOn = L("shadowOn"); s.locTexel = L("shadowTexel"); s.locSombraLeve = L("uSombraLeve"); s.locSombraBorda = L("uSombraBorda"); s.locFolga = L("uFolga"); s.locPenumbra = L("uPenumbra");
  s.locLuz = L("uLuz"); s.locNLuz = L("uNLuz"); s.locFarol = L("uFarol"); s.locFarolDir = L("uFarolDir"); s.locClarao = L("uClarao");
  s.locRecolor = L("uRecolor"); s.locShirt = L("uShirt"); s.locPants = L("uPants");
  s.locMolhado = L("uMolhado"); s.locChuva = L("uChuva"); s.locNado = L("uNado");
  s.locSkin = L("uSkin"); s.locSH = L("uSH"); s.locAmbMapa = L("uAmbMapa"); s.locEf = L("uEf");
  { const int u = 13; SetShaderValue(s.sh, s.locAmbMapa, &u, SHADER_UNIFORM_INT); } // Ambiente::UNIDADE
  s.locBoneIds = GetShaderLocationAttrib(s.sh, "vertexBoneIndices");
  s.locBoneWeights = GetShaderLocationAttrib(s.sh, "vertexBoneWeights");
  s.locBoneMatrices = L("boneMatrices");
  s.sh.locs[SHADER_LOC_VERTEX_BONEIDS] = -1; s.sh.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = -1; s.sh.locs[SHADER_LOC_MATRIX_BONETRANSFORMS] = -1;
  Materiais::ligar(s.sh);
  const float zero = 0, r0[4] = {1, 1, 1, 0};
  SetShaderValue(s.sh, s.locSkin, &zero, SHADER_UNIFORM_FLOAT); SetShaderValue(s.sh, s.locShadowOn, &zero, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s.sh, s.locRecolor, r0, SHADER_UNIFORM_VEC4); SetShaderValue(s.sh, s.locCentro, s.centro, SHADER_UNIFORM_VEC2);
}
inline State load(Color sky, float density, Nivel n = COMPLETO) {
  State s; s.feito = n;
  s.sh = LoadShaderFromMemory(n == COMPLETO ? Glsl::fonte(VS).c_str() : fonteLeve(VS).c_str(), fragDe(n).c_str());
  locais(s);
  const float c[3] = {sky.r / 255.f, sky.g / 255.f, sky.b / 255.f};
  SetShaderValue(s.sh, s.locFogCol, c, SHADER_UNIFORM_VEC3);
  SetShaderValue(s.sh, s.locDensity, &density, SHADER_UNIFORM_FLOAT);
  s.depth = LoadShaderFromMemory(Glsl::fonte(VS_DEPTH).c_str(), Glsl::fonte(FS_DEPTH).c_str());
  return s;
}
/** Centro da cidade (mosaico português nas calçadas): guardado para voltar quando o programa é religado. */
inline void centro(State &s, float x, float z) { s.centro[0] = x; s.centro[1] = z; SetShaderValue(s.sh, s.locCentro, s.centro, SHADER_UNIFORM_VEC2); }
/** Troca entre o shader completo e o leve com o jogo aberto (menu de pausa ou qualidade automática). true = trocou: os
 *  uniforms de cada quadro voltam no próximo, os de qualidade quem chama refaz. */
inline bool variante(State &s, Nivel n) {
  if (s.feito == n) return false;
  if (!Programa::religar(s.sh.id, n == COMPLETO ? Glsl::fonte(VS).c_str() : fonteLeve(VS).c_str(), fragDe(n).c_str())) return false;
  s.feito = n; locais(s);
  return true;
}
inline void vec3u(const Shader &sh, int loc, Vector3 v) { const float p[3] = {v.x, v.y, v.z}; SetShaderValue(sh, loc, p, SHADER_UNIFORM_VEC3); }
/** Luz ambiente simples, só céu em cima e chão embaixo (o jogo usa render/Ambiente). */
inline void luzSimples(const State &s, Vector3 ceu, Vector3 chao) { const Vector3 v[4] = {Vector3Scale(Vector3Add(ceu, chao), 0.5f), {0, 0, 0}, Vector3Scale(Vector3Subtract(ceu, chao), 0.5f), {0, 0, 0}}; SetShaderValueV(s.sh, s.locSH, v, SHADER_UNIFORM_VEC3, 4); }
inline void floatu(const Shader &sh, int loc, float v) { SetShaderValue(sh, loc, &v, SHADER_UNIFORM_FLOAT); }
/** Quem nada (render/Agua): lugar, rumo e força do rastro, 0 = ninguém. */
inline void nado(const State &s, float x, float z, float rumo, float forca) { const float v[4] = {x, z, rumo, forca}; SetShaderValue(s.sh, s.locNado, v, SHADER_UNIFORM_VEC4); }
/** Todo quadro: posição da câmera (sem alocação). */
inline void frame(const State &s, Vector3 cam) { vec3u(s.sh, s.locCam, cam); }
}
