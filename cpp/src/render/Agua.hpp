#pragma once
/**
 * ÁGUA dos lagos, rios e córregos: um trecho de shader só, usado pelas duas versões do shader do mundo (Fog::FS e Fog::FS_LEVE).
 *  - ondas: a camada 21 das texturas (inclinação em R,G) lida em 2 ou 3 tamanhos que andam em direções diferentes; de longe a própria
 *    textura alisa, e sobra o espelho calmo, sem cintilar. Manchas grandes deixam trechos encrespados e trechos parados;
 *  - cor: verde escuro no fundo, barro claro na margem (a distância da margem vem no vértice, ver ChunkBuilder::buildAreas);
 *  - reflexo do céu e da mata da outra margem, mais forte quanto mais de lado se olha (Fresnel), e o brilho do sol nas ondas;
 *  - espuma que vai e vem na margem, anéis da chuva e o rastro de quem nada (uNado).
 * Devolve a cor do corpo da água (que ainda recebe luz e sombra) e, em `brilho`, o que ela reflete (que não recebe).
 */
namespace Agua {
constexpr int CAMADA = 21;
inline constexpr const char *GLSL = R"(
uniform vec4 uNado; // quem nada: x, z, rumo e força do rastro (0 = ninguém)
vec3 aguaOndas(vec2 p, float t, float enche) { // xy = inclinação, z = manchas
  float mancha = texture(uMatCor, vec3(p * 0.0045 + vec2(t * 0.0011, 0.0), 21.0)).b, forca = mix(0.10, 0.34, smoothstep(0.36, 0.66, mancha)) + 0.22 * enche;
  vec3 a = texture(uMatCor, vec3(p * 0.050 + vec2(t * 0.013, t * 0.008), 21.0)).rgb;
  vec2 q = vec2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8); vec3 b = texture(uMatCor, vec3(q * 0.171 + vec2(-t * 0.024, t * 0.017), 21.0)).rgb;
  vec2 s = (a.rg - 0.502) * 0.9 + (b.rg - 0.502);
#ifndef SIMPLES
  q = vec2(p.x * 0.5 + p.y * 0.866, -p.x * 0.866 + p.y * 0.5); s += (texture(uMatCor, vec3(q * 0.47 + vec2(t * 0.041, t * 0.052), 21.0)).rg - 0.502) * 0.8;
#endif
  return vec3(s * forca, a.b * 0.5 + b.b * 0.5);
}
/** `param`: 1 + metros até a margem / 12; 0 = córrego da serra (raso). `ceu` = cor do céu no alto; `horiz` = no horizonte. */
vec3 aguaCor(vec3 P, vec3 V, float dist, float param, vec3 ceu, vec3 horiz, float chuva, out vec3 brilho, out vec3 n) {
  float b = param >= 1.0 ? (param - 1.0) * 12.0 : 0.9; vec3 o = aguaOndas(P.xz, time, chuva); vec2 s = o.xy; float espuma = 0.0;
  vec2 d = P.xz - uNado.xy; float r2 = dot(d, d);
  if (uNado.w > 0.0 && r2 < 64.0) { // anéis que se abrem do corpo e a esteira atrás dele
    float r = sqrt(r2) + 0.001; vec2 fr = vec2(sin(uNado.z), cos(uNado.z)); float atras = -dot(d, fr), lado = abs(d.x * fr.y - d.y * fr.x);
    s += d / r * (sin(r * 6.5 - time * 7.0) * exp(-r * 0.75) * 0.30 * uNado.w);
    espuma = smoothstep(0.85, 0.25, r) * 0.45 + smoothstep(0.0, 0.6, atras) * exp(-atras * 0.9) * smoothstep(0.16 + atras * 0.10, 0.05, abs(lado - 0.12 - atras * 0.20)) * 0.7;
    espuma *= uNado.w * smoothstep(0.46, 0.60, texture(uMatCor, vec3(P.xz * 0.55 + time * 0.05, 21.0)).b);
  }
#ifndef LEVE_AGUA
  if (chuva > 0.05 && dist < 30.0) { // anéis dos pingos
    vec2 g = P.xz * 2.2, c = floor(g), l = fract(g) - 0.5; float h1 = fract(sin(dot(c, vec2(12.9898, 78.233))) * 43758.5453), fase = fract(time * 0.9 + h1), rr = length(l);
    s += l / (rr + 0.01) * (sin((rr - fase * 0.5) * 42.0) * smoothstep(0.09, 0.0, abs(rr - fase * 0.5)) * (1.0 - fase) * 0.5 * chuva * smoothstep(30.0, 18.0, dist));
  }
#endif
  n = normalize(vec3(-s.x, 1.0, -s.y));
  float nv = clamp(dot(V, n), 0.0, 1.0), k = 1.0 - nv, fr = 0.03 + 0.93 * k * k * k * k * k;
  vec3 R = reflect(-V, n); R.y = abs(R.y);
  // a outra margem: copas escuras acima da linha da água, com a altura variando pela direção
  float az = atan(R.x, R.z), copa = 0.045 + 0.030 * sin(az * 7.0 + 1.3) + 0.018 * sin(az * 23.0) + 0.010 * sin(az * 61.0);
  vec3 alto = mix(horiz, ceu, smoothstep(0.02, 0.50, R.y));
#ifdef CEU_AGUA
  if (uEf.x > 0.5) alto = CEU_AGUA(R); // com as nuvens
#endif
  vec3 esp = mix(alto, horiz * vec3(0.30, 0.36, 0.26), smoothstep(copa + 0.05, copa - 0.02, R.y) * 0.66);
  // corpo da água: a luz some com a fundura
  float raso = exp(-b * 0.50); vec3 fundo = vec3(0.40, 0.34, 0.22) * (0.80 + 0.40 * o.z);
#ifndef SIMPLES
  if (b < 7.0 && dist < 40.0) { // teias de luz do sol no fundo raso
    vec2 f = (P.xz - V.xz * 0.5) * 0.13; float t1 = texture(uMatCor, vec3(f + time * 0.012, 21.0)).b, t2 = texture(uMatCor, vec3(f.yx * 0.87 - time * 0.010 + 0.4, 21.0)).b;
    fundo += vec3(0.12, 0.115, 0.08) * smoothstep(0.10, 0.0, abs(t1 - t2)) * (1.0 - night) * smoothstep(40.0, 15.0, dist);
  }
#endif
#ifndef LEVE_AGUA
  if (dist < 45.0) { vec2 fino = texture(uMatCor, vec3(P.xz * 1.37 - vec2(time * 0.09, time * 0.06), 21.0)).rg - 0.502; n = normalize(vec3(n.x - fino.x * 0.30, n.y, n.z - fino.y * 0.30)); } // cintilar miúdo de perto
#endif
  vec3 corpo = mix(vec3(0.050, 0.105, 0.085) * (0.85 + 0.35 * o.z), fundo * vec3(0.80, 0.86, 0.66), raso * 0.85);
  // espuma da margem: uma linha fina que avança e recua
  float beira = 0.34 + 0.20 * sin(time * 0.8 + o.z * 14.0) + 0.5 * (o.z - 0.5);
  if (param >= 1.0) espuma += smoothstep(beira, beira * 0.35, b) * smoothstep(0.42, 0.66, o.z + 0.06) * 0.42;
  corpo = mix(corpo, vec3(0.80, 0.83, 0.82), clamp(espuma, 0.0, 0.85));
  float sol = max(dot(reflect(-V, n), sunDir), 0.0), dia = (1.0 - night) * (1.0 - 0.9 * chuva);
  brilho = esp * fr * (1.0 - 0.7 * min(espuma, 1.0)) + sunCol * (pow(sol, 260.0) * 1.2 + pow(sol, 28.0) * 0.10) * dia;
  return corpo * (1.0 - fr);
}
)";
}
