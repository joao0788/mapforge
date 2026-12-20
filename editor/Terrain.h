// MAPFORGE — terreno: heightmap esculpível + pintura de materiais.
// Lógica pura (sem OpenGL), testável no host.
#pragma once
#include "MapData.h"
#include <cmath>
#include <algorithm>

namespace mf {

// Ruído determinístico simples para padrões procedurais
inline float ruido2d(int x, int y, int seed = 0) {
    uint32_t h = (uint32_t)(x * 374761393 + y * 668265263 + seed * 974634211);
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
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

    // modo: 0 levantar, 1 abaixar, 2 suavizar, 3 achatar (para altura alvo)
    void esculpir(float cx, float cz, float raio, float forca, int modo, float alvo = 0) {
        int n = N();
        std::vector<float> copia = (modo == 2) ? mapa->alturas : std::vector<float>();
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                float x = -tamanho()/2 + i * passo();
                float z = -tamanho()/2 + j * passo();
                float d = std::sqrt((x-cx)*(x-cx) + (z-cz)*(z-cz));
                if (d > raio) continue;
                float peso = 0.5f + 0.5f * std::cos(3.14159265f * d / raio); // falloff suave
                float& h = mapa->alturas[j * n + i];
                if (modo == 0) h += forca * peso;
                else if (modo == 1) h -= forca * peso;
                else if (modo == 3) h = lerpf(h, alvo, clampf(forca * 0.25f, 0, 1) * peso);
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
    void pintarCirculo(float cx, float cz, float raio, int matIdx, float forca) {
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
                float d = std::sqrt((x-cx)*(x-cx) + (z-cz)*(z-cz));
                if (d > raio) continue;
                float peso = clampf(forca, 0, 1) * (0.35f + 0.65f * (0.5f + 0.5f * std::cos(3.14159265f * d / raio)));
                Color c = corPadrao(m, i / (float)pn * 18.0f, j / (float)pn * 18.0f);
                uint8_t* px = &mapa->pintura[(j * pn + i) * 4];
                px[0] = (uint8_t)lerpf(px[0], clampf(c.r,0,1) * 255, peso);
                px[1] = (uint8_t)lerpf(px[1], clampf(c.g,0,1) * 255, peso);
                px[2] = (uint8_t)lerpf(px[2], clampf(c.b,0,1) * 255, peso);
                px[3] = 255;
            }
        pinturaSuja = true;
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
