// MAPFORGE — terreno: heightmap esculpível + pintura de materiais.
// Lógica pura (sem OpenGL), testável no host.
#pragma once
#include "MapData.h"
#include <cmath>
#include <algorithm>

namespace mf {

// Ruído determinístico simples para padrões procedurais
inline float ruido2d(int x, int y, int seed = 0) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 974634211u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}

// Ruido de valor suave (bilinear com smoothstep) + fBm para o gerador
inline float ruidoSuave(float x, float y, int seed = 0) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - ix, fy = y - iy;
    float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    float a = ruido2d(ix, iy, seed),     b = ruido2d(ix + 1, iy, seed);
    float c = ruido2d(ix, iy + 1, seed), d = ruido2d(ix + 1, iy + 1, seed);
    return lerpf(lerpf(a, b, sx), lerpf(c, d, sx), sy);
}
inline float fbm(float x, float y, int seed, int oitavas = 5) {
    float soma = 0, amp = 0.5f, freq = 1.0f, norm = 0;
    for (int i = 0; i < oitavas; i++) {
        soma += amp * ruidoSuave(x * freq, y * freq, seed + i * 131);
        norm += amp; amp *= 0.5f; freq *= 2.03f;
    }
    return soma / norm; // 0..1
}

// Cor do padrão procedural de um material num ponto (u,v em 0..1 repetível)
inline Color corPadrao(const MaterialDef& m, float u, float v) {
    float fu = u - std::floor(u), fv = v - std::floor(v);
    float t = 0;
    switch (m.padrao) {
        case 1: { // ruído em blocos
            int bx = (int)(u * 24), by = (int)(v * 24);
            t = ruido2d(bx, by, (int)(m.cor.r * 997)) * 0.9f;
            break; }
        case 2: t = (((int)(u * 6) + (int)(v * 6)) % 2) ? 0.85f : 0.1f; break; // xadrez
        case 3: { // tijolo
            int linha = (int)(v * 8);
            float desloc = (linha % 2) ? 0.5f : 0.0f;
            float fx = fu * 4 + desloc; fx -= std::floor(fx);
            float fy = fv * 8; fy -= std::floor(fy);
            t = (fx < 0.08f || fy < 0.14f) ? 1.0f : ruido2d((int)(u*4), linha, 7) * 0.35f;
            break; }
        case 4: { // listras / veios
            float s = std::sin((fu * 6.0f + ruido2d((int)(v*30), 3, 11) * 0.6f) * 6.2831f);
            t = 0.5f + 0.5f * s; t *= 0.8f;
            break; }
        case 5: { // pontinhos (areia/cascalho)
            t = ruido2d((int)(u * 90), (int)(v * 90), 5);
            t = t > 0.75f ? 0.9f : t * 0.35f;
            break; }
        case 6: { // grade (concreto/metal/neon)
            float fx = fu * 4; fx -= std::floor(fx);
            float fy = fv * 4; fy -= std::floor(fy);
            t = (fx < 0.05f || fy < 0.05f) ? 0.95f : 0.12f;
            break; }
        default: t = 0.15f;
    }
    return mixColor(m.cor, m.cor2, clampf(t, 0, 1));
}

struct Terrain {
    MapData* mapa = nullptr;
    bool alturasSujas = true;
    bool pinturaSuja = true;

    int N() const { return mapa->terrenoN; }
    float tamanho() const { return mapa->terrenoTamanho; }
    float passo() const { return tamanho() / (N() - 1); }

    void inicializarPadrao() {
        int n = N();
        mapa->alturas.assign(n * n, 0.0f);
        // ilha suave de exemplo: colina central + lago
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                float x = -tamanho()/2 + i * passo();
                float z = -tamanho()/2 + j * passo();
                float d = std::sqrt(x*x + z*z) / (tamanho() * 0.5f);
                float h = 7.0f * std::exp(-d * d * 3.2f) - 2.2f * d * d;
                float dl = std::sqrt((x-26)*(x-26) + (z-20)*(z-20));
                h -= 3.4f * std::exp(-dl*dl / 180.0f);
                mapa->alturas[j * n + i] = h;
            }
        int pn = mapa->pinturaN;
        mapa->pintura.assign(pn * pn * 4, 255);
        preencherMaterial(indiceMaterial("grama"));
        // areia ao redor do lago e caminho de terra
        pintarCirculo(26, 20, 15, indiceMaterial("areia"), 1.0f);
        for (float t = 0; t <= 1.0f; t += 0.02f)
            pintarCirculo(lerpf(-40, 24, t), lerpf(-34, 16, t), 3.2f, indiceMaterial("terra"), 0.9f);
        pintarCirculo(0, 0, 10, indiceMaterial("floresta"), 0.55f);
        alturasSujas = pinturaSuja = true;
    }

    float alturaEm(float x, float z) const {
        int n = N();
        float fx = (x + tamanho()/2) / passo();
        float fz = (z + tamanho()/2) / passo();
        fx = clampf(fx, 0, n - 1.001f); fz = clampf(fz, 0, n - 1.001f);
        int i = (int)fx, j = (int)fz;
        float tx = fx - i, tz = fz - j;
        auto H = [&](int ii, int jj) { return mapa->alturas[jj * n + ii]; };
        return lerpf(lerpf(H(i,j), H(i+1,j), tx), lerpf(H(i,j+1), H(i+1,j+1), tx), tz);
    }

    // Peso do pincel: forma 0=circular 1=quadrada; suavidade 0=borda dura 1=macia
    static float pesoPincel(float dx, float dz, float raio, int forma, float suavidade) {
        float t = (forma == 1) ? std::max(std::fabs(dx), std::fabs(dz)) / raio
                               : std::sqrt(dx * dx + dz * dz) / raio;
        if (t >= 1.0f) return 0.0f;
        // suavidade 0 = topo plano ate 85% do raio; 1 = queda desde o centro
        float inicio = lerpf(0.85f, 0.0f, clampf(suavidade, 0, 1));
        if (t <= inicio) return 1.0f;
        float u = (t - inicio) / (1.0f - inicio);
        return 0.5f + 0.5f * std::cos(3.14159265f * u);
    }

    // modo: 0 levantar, 1 abaixar, 2 suavizar, 3 achatar, 4 plato (degraus)
    void esculpir(float cx, float cz, float raio, float forca, int modo, float alvo = 0,
                  int forma = 0, float suavidade = 0.6f) {
        int n = N();
        std::vector<float> copia = (modo == 2) ? mapa->alturas : std::vector<float>();
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                float x = -tamanho()/2 + i * passo();
                float z = -tamanho()/2 + j * passo();
                float peso = pesoPincel(x - cx, z - cz, raio, forma, suavidade);
                if (peso <= 0) continue;
                float& h = mapa->alturas[j * n + i];
                if (modo == 0) h += forca * peso;
                else if (modo == 1) h -= forca * peso;
                else if (modo == 3) h = lerpf(h, alvo, clampf(forca * 0.25f, 0, 1) * peso);
                else if (modo == 4) { // plato: quantiza em degraus de 2.5
                    float degrau = std::round(h / 2.5f) * 2.5f;
                    h = lerpf(h, degrau, clampf(forca * 0.65f, 0, 1) * peso);
                }
                else if (modo == 2) {
                    float soma = 0; int cont = 0;
                    for (int dj = -1; dj <= 1; dj++)
                        for (int di = -1; di <= 1; di++) {
                            int ii = i + di, jj = j + dj;
                            if (ii < 0 || jj < 0 || ii >= n || jj >= n) continue;
                            soma += copia[jj * n + ii]; cont++;
                        }
                    h = lerpf(h, soma / cont, clampf(forca * 0.3f, 0, 1) * peso);
                }
                h = clampf(h, -12.0f, 40.0f);
            }
        alturasSujas = true;
    }

    void preencherMaterial(int matIdx) {
        const auto& m = materiais()[matIdx];
        int pn = mapa->pinturaN;
        for (int j = 0; j < pn; j++)
            for (int i = 0; i < pn; i++) {
                Color c = corPadrao(m, i / (float)pn * 18.0f, j / (float)pn * 18.0f);
                uint8_t* px = &mapa->pintura[(j * pn + i) * 4];
                px[0] = (uint8_t)(clampf(c.r,0,1) * 255);
                px[1] = (uint8_t)(clampf(c.g,0,1) * 255);
                px[2] = (uint8_t)(clampf(c.b,0,1) * 255);
                px[3] = 255;
            }
        pinturaSuja = true;
    }

    // Pinta um círculo do material no mapa (mistura suave nas bordas)
    void pintarCirculo(float cx, float cz, float raio, int matIdx, float forca,
                       int forma = 0, float suavidade = 0.6f) {
        const auto& m = materiais()[matIdx];
        int pn = mapa->pinturaN;
        float escala = pn / tamanho();
        int i0 = std::max(0, (int)((cx - raio + tamanho()/2) * escala));
        int i1 = std::min(pn - 1, (int)((cx + raio + tamanho()/2) * escala));
        int j0 = std::max(0, (int)((cz - raio + tamanho()/2) * escala));
        int j1 = std::min(pn - 1, (int)((cz + raio + tamanho()/2) * escala));
        for (int j = j0; j <= j1; j++)
            for (int i = i0; i <= i1; i++) {
                float x = i / escala - tamanho()/2;
                float z = j / escala - tamanho()/2;
                float pesoBruto = pesoPincel(x - cx, z - cz, raio, forma, suavidade);
                if (pesoBruto <= 0) continue;
                float peso = clampf(forca, 0, 1) * (0.30f + 0.70f * pesoBruto);
                Color c = corPadrao(m, i / (float)pn * 18.0f, j / (float)pn * 18.0f);
                uint8_t* px = &mapa->pintura[(j * pn + i) * 4];
                px[0] = (uint8_t)lerpf(px[0], clampf(c.r,0,1) * 255, peso);
                px[1] = (uint8_t)lerpf(px[1], clampf(c.g,0,1) * 255, peso);
                px[2] = (uint8_t)lerpf(px[2], clampf(c.b,0,1) * 255, peso);
                px[3] = 255;
            }
        pinturaSuja = true;
    }

    // Pintura automatica por altura/inclinacao (pos-gerador ou pos-escultura)
    void pintarAutomatico(float nivelAgua, int seed = 0) {
        int pn = mapa->pinturaN;
        if ((int)mapa->pintura.size() != pn * pn * 4) mapa->pintura.assign(pn * pn * 4, 255);
        float escala = pn / tamanho();
        for (int j = 0; j < pn; j++)
            for (int i = 0; i < pn; i++) {
                float x = i / escala - tamanho() / 2;
                float z = j / escala - tamanho() / 2;
                float h = alturaEm(x, z);
                float e = passo();
                float inclinacao = std::sqrt(
                    std::pow(alturaEm(x + e, z) - alturaEm(x - e, z), 2) +
                    std::pow(alturaEm(x, z + e) - alturaEm(x, z - e), 2)) / (2 * e);
                float variacao = fbm(x * 0.045f + 40, z * 0.045f + 40, seed + 900, 3);
                const char* id;
                if (h < nivelAgua - 0.4f) id = "areia_molhada";
                else if (h < nivelAgua + 0.9f) id = "areia";
                else if (h > 19.0f && inclinacao < 1.15f) id = "neve";
                else if (inclinacao > 0.95f) id = "rocha";
                else if (inclinacao > 0.62f) id = (variacao > 0.55f) ? "pedra" : "terra";
                else if (h > 11.0f) id = (variacao > 0.5f) ? "grama_seca" : "grama";
                else if (variacao > 0.58f) id = "floresta";
                else if (variacao < 0.34f) id = "grama_seca";
                else id = "grama";
                const auto& m = materiais()[indiceMaterial(id)];
                Color c = corPadrao(m, i / (float)pn * 18.0f, j / (float)pn * 18.0f);
                uint8_t* px = &mapa->pintura[(j * pn + i) * 4];
                px[0] = (uint8_t)(clampf(c.r, 0, 1) * 255);
                px[1] = (uint8_t)(clampf(c.g, 0, 1) * 255);
                px[2] = (uint8_t)(clampf(c.b, 0, 1) * 255);
                px[3] = 255;
            }
        pinturaSuja = true;
    }

    // Gerador de terreno por preset. tipo: 0 Ilha, 1 Montanhas, 2 Vale,
    // 3 Planicie. Deterministico pela seed. Retorna o nivel de agua ideal.
    float gerarPreset(int tipo, int seed) {
        int n = N();
        if ((int)mapa->alturas.size() != n * n) mapa->alturas.assign(n * n, 0.0f);
        float nivelAgua = 0.6f;
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                float x = -tamanho() / 2 + i * passo();
                float z = -tamanho() / 2 + j * passo();
                float nx = x / tamanho() + 0.5f, nz = z / tamanho() + 0.5f; // 0..1
                float dCentro = std::sqrt((nx - 0.5f) * (nx - 0.5f) +
                                          (nz - 0.5f) * (nz - 0.5f)) * 2.0f; // 0 centro, ~1.4 canto
                float ruido = fbm(nx * 4.2f, nz * 4.2f, seed, 5);
                float detalhe = fbm(nx * 11.0f, nz * 11.0f, seed + 55, 4);
                float h = 0;
                if (tipo == 0) {          // Ilha: massa central, oceano nas bordas
                    float mascara = clampf(1.25f - dCentro * 1.55f, 0, 1);
                    mascara = mascara * mascara * (3 - 2 * mascara);
                    h = -5.5f + mascara * (4.0f + ruido * 13.0f) + (detalhe - 0.5f) * 2.2f * mascara;
                    nivelAgua = 0.4f;
                } else if (tipo == 1) {   // Montanhas: cristas com ridged noise
                    float crista = 1.0f - std::fabs(ruido * 2.0f - 1.0f);
                    crista = crista * crista;
                    h = -1.5f + crista * 27.0f + (detalhe - 0.5f) * 3.0f;
                    nivelAgua = 0.2f;
                } else if (tipo == 2) {   // Vale: rio serpenteando no meio
                    float rioX = 0.5f + 0.20f * std::sin(nz * 9.0f + seed * 0.37f);
                    float distRio = std::fabs(nx - rioX);
                    float paredes = clampf(distRio * 3.4f, 0, 1);
                    paredes = paredes * paredes;
                    h = -2.6f + paredes * (7.0f + ruido * 12.0f) + (detalhe - 0.5f) * 1.8f;
                    nivelAgua = -0.6f;
                } else {                  // Planicie: colinas suaves + lago raso
                    h = 1.6f + (ruido - 0.5f) * 5.2f + (detalhe - 0.5f) * 1.1f;
                    float dl = std::sqrt((nx - 0.68f) * (nx - 0.68f) + (nz - 0.62f) * (nz - 0.62f));
                    h -= 3.6f * std::exp(-dl * dl / 0.012f);
                    nivelAgua = 0.5f;
                }
                mapa->alturas[j * n + i] = clampf(h, -12.0f, 40.0f);
            }
        alturasSujas = true;
        pintarAutomatico(nivelAgua, seed);
        return nivelAgua;
    }

    // Caminho: suaviza/nivela o terreno sob o pincel (para estrada/trilha)
    void suavizarCaminho(float cx, float cz, float raio) {
        int n = N();
        float soma = 0, pesos = 0;
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                float x = -tamanho() / 2 + i * passo();
                float z = -tamanho() / 2 + j * passo();
                float p = pesoPincel(x - cx, z - cz, raio, 0, 0.7f);
                if (p > 0) { soma += mapa->alturas[j * n + i] * p; pesos += p; }
            }
        if (pesos <= 0) return;
        float media = soma / pesos;
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                float x = -tamanho() / 2 + i * passo();
                float z = -tamanho() / 2 + j * passo();
                float p = pesoPincel(x - cx, z - cz, raio, 0, 0.7f);
                if (p > 0) {
                    float& h = mapa->alturas[j * n + i];
                    h = lerpf(h, media, clampf(p * 0.55f, 0, 1));
                }
            }
        alturasSujas = true;
    }

    // Marcha o raio até bater no terreno. Retorna true e o ponto.
    bool raycast(const Ray& ray, Vec3& ponto) const {
        float t = 0;
        Vec3 anterior = ray.origin;
        for (int passoI = 0; passoI < 400; passoI++) {
            t += 0.6f;
            Vec3 p = ray.origin + ray.dir * t;
            if (std::fabs(p.x) > tamanho()/2 + 30 || std::fabs(p.z) > tamanho()/2 + 30 || p.y < -20)
                return false;
            if (p.y <= alturaEm(p.x, p.z)) {
                // refina por bisseção
                float lo = t - 0.6f, hi = t;
                for (int k = 0; k < 18; k++) {
                    float mid = (lo + hi) * 0.5f;
                    Vec3 q = ray.origin + ray.dir * mid;
                    if (q.y <= alturaEm(q.x, q.z)) hi = mid; else lo = mid;
                }
                ponto = ray.origin + ray.dir * hi;
                (void)anterior;
                return true;
            }
            anterior = p;
        }
        return false;
    }
};

} // namespace mf
