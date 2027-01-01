#pragma once
/**
 * SHADER DO MUNDO, VERSÃO LEVE (Baixo e Médio: celular, navegador e vídeo integrado). Mesmos materiais, uniforms e malhas de
 * Fog::FS, com uma fração da conta por pixel:
 *  - a luz (céu, sol e postes) vem pronta do vértice (Fog::VS com LEVE); aqui só entram a sombra e o farol;
 *  - sem ruído, sem loja por dentro, sem pedra e folha desenhadas uma a uma, sem relevo;
 *  - SEM `discard`: com ele a placa do celular não descarta antes o que está escondido, e cada prédio atrás de outro é
 *    pintado à toa (as texturas do jogo não têm transparência);
 *  - névoa sem raiz quadrada.
 */
namespace Fog {
inline const char *FS_LEVE = R"(#version 330
in vec2 fragTexCoord; in vec2 fragInf; in vec4 fragColor; in vec3 fragPos; in vec3 fragNormal; in vec3 fragLuz; in float fragSol;
uniform sampler2D texture0; uniform vec4 colDiffuse;
uniform vec3 camPos; uniform vec3 fogColor; uniform float fogDensity;
uniform vec3 sunDir; uniform vec3 sunCol; uniform vec3 skyRefl;
uniform float night; uniform vec2 centro;
uniform mat4 lightVP; uniform sampler2D shadowMap; uniform float shadowOn; uniform float shadowTexel; uniform vec3 uSombraBorda; uniform float uFolga;
uniform vec4 uRecolor; uniform vec3 uShirt; uniform vec3 uPants;
uniform vec4 uFarol; uniform vec3 uFarolDir; uniform vec4 uLuzes;
uniform float uMolhado; uniform float uClarao; uniform float uChuva; uniform float time;
//MATERIAIS
#define LEVE_AGUA 1
//AGUA
out vec4 finalColor;
float hh(vec2 p) { p = fract(p * vec2(0.1031, 0.1130)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float faixa(float x, float a, float b, float w) { return clamp((min(x + w * 0.5, b) - max(x - w * 0.5, a)) / w, 0.0, 1.0); }
float sombra(vec3 p) {
  vec3 q = (lightVP * vec4(p, 1.0)).xyz * 0.5 + 0.5; // câmera do sol é ortográfica: w = 1
  vec2 e = abs(q.xy - 0.5 - uSombraBorda.xy) * 2.0 * uSombraBorda.z; float b = max(e.x, e.y);
  if (b >= 1.0 || q.z >= 1.0) return 1.0;
  vec2 t = q.xy / shadowTexel - 0.5, f = fract(t), c = (floor(t) + 0.5) * shadowTexel; float z = q.z - uFolga;
  vec4 l = step(vec4(z), vec4(texture(shadowMap, c).r, texture(shadowMap, c + vec2(shadowTexel, 0.0)).r,
                              texture(shadowMap, c + vec2(0.0, shadowTexel)).r, texture(shadowMap, c + vec2(shadowTexel)).r));
  return mix(mix(mix(l.x, l.y, f.x), mix(l.z, l.w, f.x), f.y), 1.0, smoothstep(0.8, 1.0, b));
}
void main() {
  float m = floor(fragInf.x + 0.5);
  vec3 V = camPos - fragPos; float d2 = dot(V, V), f = 1.0 - exp(-d2 * fogDensity * fogDensity);
  float cl = max(-dot(V, sunDir), 0.0); cl = cl * cl / d2; // cosseno² com a direção do sol
  vec3 nev = fogColor + sunCol * (uClarao * cl * cl);
  vec2 uv = fragTexCoord; vec3 vc = fragColor.rgb, c = vc, emis = vec3(0.0);
  vec2 w = max(fwidth(uv), vec2(1e-4));
  float espelho = 0.0, alfa = 1.0;
  float est = hh(floor(vc.rg * 255.0 + 0.5) * 1.7 + 3.0);
  vec3 ct = camadaDe(m, est, 1.0 - fragColor.a, uv, fragPos, fragNormal), tx = ct.z < 0.0 ? vec3(1.0) : texture(uMatCor, vec3(ct.xy, ct.z)).rgb * 2.0; // uma leitura por pixel dá a superfície
  if (m < 0.5) { // liso ou com textura: pessoas, peças de rua, carros por dentro
    vec4 t = texture(texture0, uv) * (fragInf.y < -0.5 ? vec4(1.0) : colDiffuse) * fragColor; c = t.rgb; alfa = t.a;
    if (fragInf.y < -0.5 && vc.r > 0.06 && vc.r < 0.10 && vc.b < 0.10) c *= 2.7; // borracha do carro: cinza de pneu, para a luz mostrar que é redondo (quase preta, de frente virava um quadrado)
    if (uRecolor.w > 0.5) { // Nathan recolorido (só sem os modelos da multidão)
      float mx = max(c.r, max(c.g, c.b)), claro = smoothstep(0.50, 0.63, mx), azul = step(c.r * 1.04, c.b) * (1.0 - claro), pele = step(c.b * 1.07, c.r) * step(0.35, mx);
      c = mix(c, uPants * (0.55 + mx), azul); c = mix(c, uShirt * (0.4 + 0.7 * mx), claro * step(c.r, c.b + 0.03)); c = mix(c, min(c * uRecolor.xyz, vec3(1.0)), pele * (1.0 - azul));
    }
    if (uRecolor.w < -0.5) { // roupa na cor da pessoa (render/Multidao::vestir): o brilho do tecido fica; pele, cabelo e sapato não mudam
      float ky = fragInf.y, g = c.g / max(c.r, 0.01), bz = c.b / max(c.r, 0.01), pl = smoothstep(0.52, 0.58, g) * smoothstep(0.92, 0.84, g) * smoothstep(0.86, 0.74, bz) * smoothstep(0.10, 0.16, c.r);
      float cima = smoothstep(uRecolor.z, uRecolor.z + 0.015, ky), q = (1.0 - pl) * smoothstep(0.10, 0.13, ky) * (uRecolor.z < 0.86 ? smoothstep(1.435, 1.415, ky) : smoothstep(1.525, 1.500, ky)) * mix(uRecolor.y, uRecolor.x, cima);
      vec3 tom = mix(uPants, uShirt, cima); c = mix(c, min(tom * (0.12 + 1.15 * dot(c, vec3(0.30, 0.59, 0.11))), vec3(1.0)), q);
    }
    float pt = floor((fragInf.x - m) * 20.0 + 0.5);
    if (fragInf.y < -1.5) emis = c * night * 0.9;
    else if (pt > 8.5) emis = vc * 0.75;
    else if (pt > 6.5) emis = vec3(1.0, 0.45, 0.04) * 1.2 * (pt < 7.5 ? uLuzes.y : uLuzes.z);
  } else if (m > 31.5) { c *= tx * (0.86 + 0.22 * (0.5 + 0.5 * sin(fragPos.y * 1.7 + sin(fragPos.x * 0.21 + fragPos.z * 0.17) * 1.4))); // pedreira
  } else if (m < 7.5) { // FACHADAS: uma janela por módulo de 3,2 m; porta, garagem e vitrine no térreo
    float zn = m - 1.0, hTop = fragInf.y; vec2 vq = floor(vc.rg * 255.0 + 0.5);
    float vidro = 0.0, luzAcesa = 0.0;
    vec2 id = floor(uv / 3.2); id.y = max(id.y, 0.0); vec2 q = uv - id * 3.2;
    if (ct.z > 19.5 && ct.z < 20.5) tx = mix(vec3(1.0), tx, 0.38); // reboco velho: mancha discreta
    c *= tx;
    if (zn > 5.5) { if (est < 0.30) c = tx * 0.75; c *= est > 0.72 ? 0.80 : est < 0.30 ? 0.70 : 1.0 - 0.34 * step(uv.y, 0.75); c *= 1.0 - 0.35 * step(hTop - 0.1, uv.y); } // muro
    else if (zn > 3.5 && zn < 4.5) { // pele de vidro
      vidro = faixa(mod(uv.x, 1.6), 0.05, 1.55, w.x) * faixa(q.y, 0.0, 2.75, w.y) * step(0.0, uv.x); float h = hh(id + 5.3);
      c = mix(vec3(0.24, 0.26, 0.28), mix(vec3(0.08, 0.17, 0.21), vec3(0.30, 0.46, 0.54), h * 0.5 + q.y * 0.12), vidro); luzAcesa = vidro * (hTop < -2.5 ? 0.62 : step(h, 0.4)); espelho = vidro * 0.35; // param -3: vidro de shopping, aceso por inteiro
    } else if (zn > 4.5) { // igreja
      float cx = mod(uv.x, 4.5); vidro = faixa(cx, 1.6, 2.9, w.x) * faixa(uv.y, 2.4, 7.7, w.y);
      c = mix(c, mix(vec3(0.15, 0.2, 0.55), vec3(0.6, 0.12, 0.12), step(0.5, fract(uv.y * 1.3 + cx))), vidro); luzAcesa = vidro * 0.5;
    } else {
      if (zn > 2.5) c = tx * 0.41 * (0.85 + 0.15 * vc.r); // tijolo aparente
      else { // acabamento sorteado pelo tom da parede (os mesmos de render/Fog)
        float ac = hh(vq * 0.83 + 41.0), alto = zn > 0.5 ? 3.2 : 1.45, longe = clamp(max(w.x, w.y) * 9.0 - 0.3, 0.0, 1.0), fino = clamp(max(w.x, w.y) * 24.0 - 0.25, 0.0, 1.0);
        if (ac > 0.40 && ac < 0.54) { if (uv.y < alto) { vec2 f2 = abs(fract(uv * 5.0) - 0.5); c = mix(vec3(0.86, 0.87, 0.85), vc.rgb * vec3(0.52, 0.56, 0.66), mix(step(f2.x + f2.y, 0.34), 0.42, longe)); } }
        else if (ac >= 0.54 && ac < 0.67) { if (uv.y < alto) { vec2 pd = uv / vec2(0.34, 0.085); pd.x += 0.37 * floor(pd.y); c = mix(vec3(0.50, 0.46, 0.40), vec3(0.72, 0.66, 0.56), mix(hh(floor(pd)), 0.5, fino)) * mix(0.55 + 0.45 * step(0.1, fract(pd.y)), 0.95, fino); } }
        else if (ac >= 0.67 && ac < 0.77) { vec2 tj = uv / vec2(0.24, 0.075); tj.x += 0.5 * mod(floor(tj.y), 2.0); vec2 ft = fract(tj); c = mix(vec3(0.56, 0.51, 0.45), mix(vec3(0.43, 0.24, 0.18), vec3(0.55, 0.33, 0.24), mix(hh(floor(tj)), 0.5, fino)), mix(step(0.05, ft.x) * step(0.14, ft.y), 0.82, fino)); }
        else if (ac >= 0.77 && ac < 0.89) c *= uv.y < 3.2 ? vec3(0.66, 0.60, 0.56) : vec3(1.05, 1.04, 1.0);
        else if (ac >= 0.89) c *= 1.0 - 0.22 * (1.0 - longe) * step(fract(uv.y / 0.40), 0.07);
      }
      // vão (janela, porta, garagem) recuado 14 cm na parede: a vista anda com o ângulo do olhar. Módulos e medidas: map/Fachada
      vec4 J = est < 0.4 ? vec4(0.70, 2.50, 1.00, 2.55) : est < 0.7 ? vec4(0.90, 2.30, 0.12, 2.35) : vec4(0.45, 2.75, 1.05, 2.45);
      float perto = clamp(1.5 - d2 * 0.0006, 0.0, 1.0), h = hh(id + vq), tem = step((id.y + 0.82) * 3.2, hTop - 0.4), porta = 0.0, gar = 0.0, ferro = 0.0;
#ifdef SIMPLES
      vec2 rec = vec2(0.0);
#else
      vec2 rec = vec2(-dot(V, vec3(fragNormal.z, 0.0, -fragNormal.x)), -V.y) / max(dot(V, fragNormal), 0.12 * sqrt(d2)) * perto;
      float es = sin(uv.x * 2.1 + vq.x) + sin(uv.x * 5.3 + vq.y) + 0.6 * sin(uv.x * 11.7); c *= 1.0 - 0.13 * smoothstep(0.2, 2.2, es) * smoothstep(hTop - 2.8, hTop, uv.y) - 0.10 * smoothstep(1.3, 0.0, uv.y + 0.18 * es); // escorrido de chuva e respingo do chão
#endif
      if (uv.y < 3.2) {
        if (zn < 0.5) { // casa: porta · janela · garagem (ou outra janela)
          float mo = mod(id.x, 3.0), k = hh(vec2(floor(id.x / 3.0), vq.y));
          if (est > 0.35) c *= mix(vec3(1.0), vec3(0.62, 0.56, 0.52), step(uv.y, 0.95));
          if (mo < 0.5) { J = vec4(1.10, 2.05, 0.0, 2.15); porta = k > 0.6 ? 2.0 : 1.0; } else if (mo > 1.5 && k > 0.45) { J = vec4(0.20, 3.00, 0.0, 2.40); gar = 1.0; } else { J = vec4(0.80, 2.40, 1.00, 2.20); ferro = 1.0; }
          tem = 1.0; h = hh(vec2(id.x, k));
        } else if (zn > 1.5) { tem = step(mod(id.x, 3.0), 0.5); gar = 1.0; J = vec4(0.20, 3.00, 0.0, 2.90); // indústria: portão a cada três módulos
        } else { // comércio: vitrine e testeira colorida
          float cx = q.x * 1.5625, k = hh(vec2(id.x, 13.0 + vq.y)), vit = faixa(cx, 0.30, 4.70, w.x * 1.56) * faixa(uv.y, 0.35, 2.45, w.y) * step(0.0, uv.x);
#ifdef SIMPLES
          vec3 fundo = mix(vec3(0.34), vec3(0.52, 0.49, 0.44), step(mod(uv.y - 0.4, 0.62), 0.42) * step(cx, 3.3) * step(0.3, fract(k * 7.0 + floor(cx * 4.0) * 0.37)));
#else
          vec2 g = vec2(clamp(cx + rec.x * 1.4, 0.32, 4.68), uv.y + rec.y * 0.9);                      // a mercadoria fica 90 cm para dentro
          float vaga = floor(g.x * 4.0), item = hh(vec2(vaga, floor((g.y - 0.4) / 0.62)) + k * 40.0), alt = mod(g.y - 0.4, 0.62), larg = fract(g.x * 4.0);
          vec3 fundo = vec3(0.20, 0.18, 0.16) * (0.6 + 0.35 * g.y), prod = mix(vec3(0.36, 0.30, 0.24), 0.12 + 0.50 * fract(vec3(3.1, 7.7, 5.3) * item), 0.55);
          float cheio = step(alt, 0.20 + 0.24 * fract(item * 23.0)) * step(0.10, larg) * step(0.2, item), perto = clamp(1.6 - w.x * 14.0, 0.0, 1.0);        // de longe as peças viram um tom só
          fundo = mix(fundo, mix(vec3(0.27, 0.23, 0.19), mix(fundo, prod, cheio), perto), step(g.x, 3.3) * step(0.4, g.y) * step(g.y, 2.2));
          fundo = mix(fundo, vec3(0.44, 0.38, 0.30), step(0.57, alt) * step(g.x, 3.3) * step(0.4, g.y) * step(g.y, 2.2) * perto);                              // tábua da prateleira
          fundo = g.y > 2.45 ? vec3(0.95, 0.92, 0.84) : fundo;
#endif
          fundo = k < 0.16 ? vec3(0.45, 0.46, 0.47) * (0.80 + 0.20 * step(0.3, fract(uv.y * 8.0))) : mix(vec3(0.30, 0.31, 0.33), fundo, faixa(abs(cx - 3.45), 0.035, 5.0, w.x));
          c = mix(c, vec3(0.30, 0.31, 0.33), faixa(cx, 0.20, 4.80, w.x) * step(uv.y, 2.53) * step(0.0, uv.x)); c = mix(c, fundo, vit);
          vec3 tst = k < 0.25 ? vec3(0.68, 0.12, 0.10) : k < 0.5 ? vec3(0.10, 0.32, 0.62) : k < 0.7 ? vec3(0.12, 0.45, 0.24) : k < 0.85 ? vec3(0.88, 0.60, 0.10) : vec3(0.22, 0.22, 0.25);
          c = mix(c, tst, faixa(cx, 0.06, 4.94, w.x) * faixa(uv.y, 2.58, 3.14, w.y) * step(0.0, uv.x));
          tem = 0.0; vidro = vit * step(0.16, k); luzAcesa = vidro * step(0.3, k); espelho = vidro * 0.30;
        }
        c *= 1.0 - 0.30 * step(uv.y, 0.35);
      }
      if (tem > 0.5 && uv.x > 0.0) {
        float mold = faixa(q.x, J.x - 0.09, J.y + 0.09, w.x) * faixa(q.y, J.z - 0.09, J.w + 0.09, w.y), vao = faixa(q.x, J.x, J.y, w.x) * faixa(q.y, J.z, J.w, w.y), meio = (J.x + J.y) * 0.5;
        vec2 p = q + rec * 0.14; float win = vao * faixa(p.x, J.x, J.y, w.x) * faixa(p.y, J.z, J.w, w.y), lx = abs(p.x - meio) / (J.y - J.x) * 2.0;
        vec3 parede = c, claro = est < 0.7 ? vec3(0.88, 0.87, 0.84) : vec3(0.26, 0.25, 0.25), gl;
        if (gar > 0.5) gl = vec3(0.56, 0.56, 0.54) * (0.80 + 0.20 * smoothstep(0.0, 0.5, fract(p.y * 4.0)));    // portão de enrolar
        else if (porta > 0.5) { vec2 a = abs(vec2(mod(p.x - J.x, 0.475) - 0.2375, mod(p.y - 0.12, 0.98) - 0.49)); // porta com almofadas
          gl = (porta > 1.5 ? vec3(0.20, 0.27, 0.33) : vec3(0.38, 0.21, 0.12)) * (1.0 - 0.28 * step(a.x, 0.17) * step(a.y, 0.40) * (1.0 - step(a.x, 0.14) * step(a.y, 0.37))); }
        else {
#ifdef SIMPLES
          gl = mix(vec3(0.05, 0.08, 0.11), vec3(0.30, 0.38, 0.46), fract(h * 7.0)) * (p.y > J.w - 0.25 ? 0.55 : 1.0);
#else
          vec2 r = p + rec * 0.45; float t = fract(h * 5.0);                                                       // cortina ou persiana, atrás do vidro
          gl = mix(vec3(0.05, 0.07, 0.09), vec3(0.20, 0.24, 0.28), fract(h * 7.0));
          if (t < 0.45) gl = mix(gl, vec3(0.62, 0.58, 0.51) * (0.80 + 0.20 * sin(r.x * 38.0)), step(0.42 + 0.3 * fract(h * 11.0), abs(r.x - meio) / (J.y - J.x) * 2.0));
          else if (t < 0.70) gl = mix(gl, vec3(0.60, 0.59, 0.55) * (0.82 + 0.18 * step(0.35, fract(r.y * 14.0))), step(mix(J.z, J.w, fract(h * 17.0) * 0.8), r.y));
          gl *= 0.62 + 0.38 * smoothstep(J.w, J.w - 0.5, p.y);                                                      // sombra da verga
#endif
          float madeira = est >= 0.4 && est < 0.7 && ferro < 0.5 && p.x > meio ? 1.0 : 0.0;
          if (madeira > 0.5) gl = vec3(0.40, 0.26, 0.16) * (0.70 + 0.30 * smoothstep(0.0, 0.5, fract(p.y * 11.0)));  // veneziana
          float folha = faixa(abs(p.x - meio), 0.03, 5.0, w.x) * step(lx, 0.94) * step(J.z + 0.05, p.y) * step(p.y, J.w - 0.05);
          gl = mix(claro * 0.85, gl, folha); espelho = max(espelho, win * folha * (1.0 - madeira) * 0.55); luzAcesa = win * step(fract(h * 13.0), 0.45);
        }
        c = mix(c, claro, mold);
#ifndef SIMPLES
        c = mix(c, vc * (p.y > J.w ? 0.38 : p.y < J.z ? 0.92 : 0.62), vao * (1.0 - win));                           // espessura da parede
#endif
        c = mix(c, gl, win);
#ifndef SIMPLES
        if (est >= 0.4 && est < 0.7 && uv.y > 3.2) c = mix(c, vec3(0.16), faixa(q.x, J.x - 0.1, J.y + 0.1, w.x) * faixa(q.y, 0.08, 1.02, w.y) * (1.0 - faixa(mod(q.x, 0.16), 0.03, 0.16, w.x)) * 0.9); // guarda-corpo
        if (ferro > 0.5) c = mix(c, vec3(0.13), vao * max(1.0 - faixa(mod(q.x, 0.15), 0.022, 0.15, w.x), 1.0 - faixa(mod(q.y, 0.55), 0.03, 0.55, w.y)) * 0.9); // grade
        c *= 1.0 - 0.28 * faixa(q.x, J.x - 0.12, J.y + 0.12, w.x) * faixa(q.y, J.z - 0.34, J.z - 0.08, w.y);          // sombra do peitoril
#endif
      }
      c *= 1.0 - 0.22 * faixa(q.y, 0.0, 0.10, w.y) * step(3.2, uv.y);                               // friso entre andares
    }
    if (zn < 3.5) c *= 1.0 - 0.22 * step(hTop - 0.45, uv.y);
    c *= 0.66 + 0.34 * clamp((uv.y + 0.3) * 0.345, 0.0, 1.0);                                       // pé da parede mais escuro
    emis = vec3(0.95, 0.72, 0.42) * (luzAcesa * night * 0.75);
  } else if (m < 9.5) { c *= tx;                                                                    // casca (o ramo, 9, tem shader próprio: render/Ramos)
  } else if (m < 10.5) { c *= mix(vec3(dot(tx, vec3(0.333))), tx * vec3(0.78, 1.05, 1.3), 0.45) * 0.90; // telha
  } else if (m < 11.5) { c *= 0.90 * tx;                                                               // laje
  } else if (m < 12.5) { // ASFALTO com a pintura
    float larg = fragColor.a * 25.5 + 0.01, pr = floor(fragInf.y + 0.5), fl = mod(pr, 16.0), len = floor(pr / 16.0), flag = mod(fl, 4.0);
    float d = abs(uv.x - larg * 0.5); c = vec3(0.262, 0.263, 0.268) * tx; espelho = uMolhado * 0.35;
#ifndef SIMPLES
    float mz = sin(fragPos.x * 0.31 + sin(fragPos.z * 0.23) * 2.0) * sin(fragPos.z * 0.37 + sin(fragPos.x * 0.19) * 1.7); // remendo com borda, mancha e trilho dos pneus
    c *= (1.0 - 0.17 * smoothstep(0.50, 0.53, mz)) * (0.97 + 0.10 * mz) * (1.0 - 0.10 * smoothstep(0.55, 0.15, abs(abs(uv.x - larg * 0.5) - larg * 0.25) - 0.45));
#endif
    if (flag > 0.5) {
      float longe = clamp(w.y * 0.6, 0.0, 1.0), zona = step(7.5, fl) * step(len - 7.4, uv.y) * step(uv.y, len - 4.6);
      if (mod(fl, 8.0) > 3.5) zona = max(zona, step(4.6, uv.y) * step(uv.y, 7.4));
      float eixo, branca = faixa(d, larg * 0.5 - 0.35, larg * 0.5 - 0.22, w.x);
      if (flag > 2.5) { eixo = 0.0; branca = max(branca, faixa(d, -0.07, 0.07, w.x) * mix(step(0.5, fract(uv.y / 6.0)), 0.5, longe)); }
      else if (flag > 1.5) { eixo = faixa(d, 0.06, 0.18, w.x); branca = max(branca, faixa(d, larg * 0.25 - 0.07, larg * 0.25 + 0.07, w.x) * mix(step(0.5, fract(uv.y / 6.0)), 0.5, longe)); }
      else eixo = faixa(d, -0.07, 0.07, w.x) * mix(step(0.45, fract(uv.y / 8.0)), 0.55, longe);
      float z = faixa(mod(uv.x, 0.9), 0.45, 0.9, w.x) * step(0.35, uv.x) * step(uv.x, larg - 0.35);
      c = mix(c, vec3(0.72, 0.54, 0.11), eixo * (1.0 - zona)); c = mix(c, vec3(0.70), mix(branca, z, zona));
    }
  } else if (m < 13.5) { // CALÇADA: placas; no Centro, ondas do mosaico português
    vec2 g = fract(fragPos.xz / 1.2); float px = w.x + w.y;
    vec2 dc = fragPos.xz - centro;
    if (dot(dc, dc) < 640000.0) c = mix(vec3(0.16), vec3(0.76, 0.74, 0.71), mix(step(0.5, fract((fragPos.x + sin(fragPos.z * 0.55) * 1.4) * 0.28)), 0.5, clamp(px, 0.0, 1.0)));
    else c = vec3(0.52, 0.51, 0.485) * tx * (1.0 - 0.18 * step(0.96, max(g.x, g.y)) * (1.0 - clamp(px * 6.0, 0.0, 1.0)));
    espelho = uMolhado * 0.25;
  } else if (m < 14.5) { // GRAMA; perto dos prédios, quintal de cimento
    float n = 0.5 + 0.25 * (sin(fragPos.x * 0.21 + sin(fragPos.z * 0.13) * 2.0) + sin(fragPos.z * 0.27 + fragPos.x * 0.08));
    c *= (0.84 + 0.16 * n) * vec3(0.86, 1.02, 0.84) * mix(vec3(dot(tx, vec3(0.333))), tx, 0.35); c = mix(c, tx * vec3(0.45, 0.435, 0.40) * (0.88 + 0.12 * n), smoothstep(0.25, 0.60, 1.0 - fragColor.a));
#ifndef SIMPLES
    vec2 g = fract(fragPos.xz / 1.8); c *= 1.0 - 0.22 * step(0.45, 1.0 - fragColor.a) * step(0.982, max(g.x, g.y)) * clamp(1.4 - d2 * 0.002, 0.0, 1.0) - 0.10 * smoothstep(0.3, 0.9, sin(fragPos.x * 0.9 + sin(fragPos.z * 0.7) * 1.8) * sin(fragPos.z * 1.1 + 2.0)); // juntas do cimento e manchas
#endif
  } else if (m < 15.5) { float di = sqrt(d2); vec3 n; c = aguaCor(fragPos, V / di, di, fragInf.y, skyRefl, fogColor, uChuva, emis, n); // ÁGUA (render/Agua)
  } else if (m < 16.5) { // TRILHO
    float a = abs(uv.x / max(fragColor.a * 25.5, 0.5) - 0.5);
    c = mix(vec3(0.38, 0.345, 0.31) * tx, vec3(0.32, 0.24, 0.18), step(0.62, fract(uv.y / 0.6)) * step(a, 0.36)); c = mix(c, vec3(0.55, 0.55, 0.58), step(abs(a - 0.16), 0.025));
  } else if (m < 17.5) { emis = vec3(1.0, 0.86, 0.6) * night * 1.6;                                 // luminária
  } else if (m < 18.5) { c = vec3(0.68, 0.67, 0.645) * tx;                                             // meio-fio
  } else if (m < 20.5) { if (m < 19.5 && fragInf.y > 0.5) c *= texture(texture0, uv).rgb;           // interior
  } else if (m < 21.5) { c *= mix(vec3(dot(tx, vec3(0.333))), tx, 0.35) * 0.95; // folhagem
  } else if (m < 22.5) { if (fragInf.y > 0.5 && c.r < 0.32) c = mix(c, vec3(0.86), clamp(d2 * 0.02 - 0.2, 0.0, 1.0)); c *= mix(vec3(1.0), colDiffuse.rgb, clamp(fragInf.y, 0.0, 1.0)); espelho = 0.30; // lataria
  } else if (m < 23.5) { c *= 0.7; espelho = 0.6;                                                   // vidro de carro
  } else if (m < 24.5) { emis = vec3(1.0, 0.95, 0.8) * night * 1.4;                                 // farol
  } else if (m < 25.5) { emis = vec3(0.9, 0.06, 0.05) * (night * 0.7 + uLuzes.x * 1.3);             // lanterna
  } else if (m < 26.5) { c *= 0.5; espelho = 0.6; alfa = 0.45;                                      // vidro transparente
  } else if (m < 27.5) { vec2 q = mod(uv, 1.5), g = mod(uv, vec2(12.0, 6.0)); // painel de concreto com as diagonais
    float lisa = step(0.5, fragInf.y); // param > 0: placa lisa e clara dos shoppings
    c *= (1.0 - (0.45 - 0.27 * lisa) * (1.0 - faixa(q.x, 0.02, 1.48, w.x) * faixa(q.y, 0.02, 1.48, w.y))) * (1.0 - 0.42 * (1.0 - lisa) * faixa((g.y - abs(g.x - 6.0)) * 0.7071, -0.03, 0.03, max(w.x, w.y))) * mix(vec3(0.92 * tx), vec3(0.97), 0.72 * lisa);
  } else if (m < 28.5) { c *= tx * vec3(0.36, 0.38, 0.30); // jardim vertical
  } else if (m < 29.5) { c = tx * 0.52;                                                             // pedra
  } else if (m < 30.5) { vec2 q = fract(uv); c *= 1.0 - 0.2 * (1.0 - faixa(q.x, 0.006, 0.994, w.x) * faixa(q.y, 0.006, 0.994, w.y)); emis = vec3(0.10); // piso polido
  } else { float fr = 1.0 - abs(dot(V, fragNormal)) * inversesqrt(d2); finalColor = vec4(mix(mix(fogColor, skyRefl, 0.4) * 0.8, nev, f), 0.10 + 0.55 * fr * fr * fr); return; } // vitrine

  float sh = shadowOn > 0.5 && fragSol > 0.0 ? sombra(fragPos) : 1.0;
  if (uMolhado > 0.0 && m > 7.5 && m < 21.5) c *= 1.0 - 0.34 * uMolhado;
  vec3 luz = fragLuz * (1.0 + 0.6 * (1.0 - sh) * (1.0 - night)) + sunCol * (fragSol * sh);
  if (uFarol.w > 0.0) {
    vec3 L = uFarol.xyz - fragPos; float d = length(L) + 0.01; L /= d;
    luz += vec3(1.0, 0.94, 0.8) * (uFarol.w * smoothstep(0.80, 0.97, -dot(L, uFarolDir)) * max(0.0, 1.0 - d / 45.0) * night * 0.8);
  }
  vec3 col;
  if ((m > 18.5 && m < 20.5) || (m > 29.5 && m < 30.5)) col = m > 29.5 ? c * 0.9 + emis : m > 19.5 ? c * 1.35 : c * (vec3(1.0, 0.97, 0.9) * (0.86 + 0.14 * fragNormal.y));
  else col = c * luz + emis;
  if (espelho > 0.0) { // reflexo do céu: mais forte olhando de lado
    float r = 1.0 - abs(dot(V, fragNormal)) * inversesqrt(d2), subindo = clamp(2.0 * dot(V, fragNormal) / d2 * fragNormal.y - V.y / sqrt(d2) + 0.6, 0.0, 1.0);
    col = mix(col, mix(fogColor * 0.5, skyRefl, subindo), espelho * (0.25 + 0.75 * r * r * r));
  }
  finalColor = vec4(mix(min(col, vec3(1.0)), nev, f), alfa);
})";
}
