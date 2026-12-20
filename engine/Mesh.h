// MAPFORGE — malha 3D da engine e construtores de primitivas.
#pragma once
#include "Math.h"
#include <vector>
#include <cstdint>

namespace mf {

struct Vertex {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float r, g, b;
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    Vec3 mn{0,0,0}, mx{0,0,0};
    bool vazio() const { return indices.empty(); }
    void calcularLimites() {
        if (vertices.empty()) { mn = mx = Vec3{}; return; }
        mn = mx = {vertices[0].x, vertices[0].y, vertices[0].z};
        for (auto& v : vertices) {
            mn.x = std::min(mn.x, v.x); mx.x = std::max(mx.x, v.x);
            mn.y = std::min(mn.y, v.y); mx.y = std::max(mx.y, v.y);
            mn.z = std::min(mn.z, v.z); mx.z = std::max(mx.z, v.z);
        }
    }
};

// Construtor incremental de malhas a partir de primitivas coloridas.
struct MeshBuilder {
    MeshData malha;
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color cor, float uvEscala = 1.0f) {
        Vec3 n = cross(b - a, d - a).normalized();
        uint32_t base = (uint32_t)malha.vertices.size();
        Vec3 pts[4] = {a, b, c, d};
        float uvs[4][2] = {{0,0},{uvEscala,0},{uvEscala,uvEscala},{0,uvEscala}};
        for (int i = 0; i < 4; i++)
            malha.vertices.push_back({pts[i].x, pts[i].y, pts[i].z, n.x, n.y, n.z,
                                      uvs[i][0], uvs[i][1], cor.r, cor.g, cor.b});
        malha.indices.insert(malha.indices.end(), {base, base+1, base+2, base, base+2, base+3});
    }
    void triangulo(Vec3 a, Vec3 b, Vec3 c, Color cor) {
        Vec3 n = cross(b - a, c - a).normalized();
        uint32_t base = (uint32_t)malha.vertices.size();
        Vec3 pts[3] = {a, b, c};
        float uvs[3][2] = {{0,0},{1,0},{0.5f,1}};
        for (int i = 0; i < 3; i++)
            malha.vertices.push_back({pts[i].x, pts[i].y, pts[i].z, n.x, n.y, n.z,
                                      uvs[i][0], uvs[i][1], cor.r, cor.g, cor.b});
        malha.indices.insert(malha.indices.end(), {base, base+1, base+2});
    }
    // Caixa com centro em (cx,cy,cz) e tamanhos sx,sy,sz
    void caixa(float cx, float cy, float cz, float sx, float sy, float sz, Color cor, float uvEscala = 1.0f) {
        float x0 = cx - sx/2, x1 = cx + sx/2;
        float y0 = cy - sy/2, y1 = cy + sy/2;
        float z0 = cz - sz/2, z1 = cz + sz/2;
        quad({x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}, cor, uvEscala); // frente
        quad({x1,y0,z0},{x0,y0,z0},{x0,y1,z0},{x1,y1,z0}, cor, uvEscala); // trás
        quad({x1,y0,z1},{x1,y0,z0},{x1,y1,z0},{x1,y1,z1}, cor, uvEscala); // direita
        quad({x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0}, cor, uvEscala); // esquerda
        quad({x0,y1,z1},{x1,y1,z1},{x1,y1,z0},{x0,y1,z0}, cor, uvEscala); // topo
        quad({x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}, cor, uvEscala); // baixo
    }
    // Pirâmide/cone de base quadrada ou redonda (lados)
    void cone(float cx, float cy, float cz, float raio, float altura, int lados, Color cor) {
        Vec3 topo{cx, cy + altura/2, cz};
        for (int i = 0; i < lados; i++) {
            float a0 = i * 6.2831853f / lados, a1 = (i + 1) * 6.2831853f / lados;
            Vec3 p0{cx + std::cos(a0) * raio, cy - altura/2, cz + std::sin(a0) * raio};
            Vec3 p1{cx + std::cos(a1) * raio, cy - altura/2, cz + std::sin(a1) * raio};
            triangulo(p0, p1, topo, cor);
        }
    }
    void cilindro(float cx, float cy, float cz, float raio, float altura, int lados, Color cor,
                  float raioTopo = -1) {
        if (raioTopo < 0) raioTopo = raio;
        for (int i = 0; i < lados; i++) {
            float a0 = i * 6.2831853f / lados, a1 = (i + 1) * 6.2831853f / lados;
            Vec3 b0{cx + std::cos(a0) * raio, cy - altura/2, cz + std::sin(a0) * raio};
            Vec3 b1{cx + std::cos(a1) * raio, cy - altura/2, cz + std::sin(a1) * raio};
            Vec3 t0{cx + std::cos(a0) * raioTopo, cy + altura/2, cz + std::sin(a0) * raioTopo};
            Vec3 t1{cx + std::cos(a1) * raioTopo, cy + altura/2, cz + std::sin(a1) * raioTopo};
            quad(b0, b1, t1, t0, cor);
            triangulo({cx, cy + altura/2, cz}, t0, t1, cor);
        }
    }
    void esfera(float cx, float cy, float cz, float raio, int aneis, int setores, Color cor) {
        for (int i = 0; i < aneis; i++) {
            float t0 = i * 3.14159265f / aneis, t1 = (i + 1) * 3.14159265f / aneis;
            for (int j = 0; j < setores; j++) {
                float p0 = j * 6.2831853f / setores, p1 = (j + 1) * 6.2831853f / setores;
                auto P = [&](float t, float p) {
                    return Vec3{cx + raio * std::sin(t) * std::cos(p),
                                cy + raio * std::cos(t),
                                cz + raio * std::sin(t) * std::sin(p)};
                };
                quad(P(t1,p0), P(t1,p1), P(t0,p1), P(t0,p0), cor);
            }
        }
    }
    // Rampa: sobe de z+ (baixo) para z- (alto)
    void rampa(float cx, float cy, float cz, float sx, float sy, float sz, Color cor) {
        float x0 = cx - sx/2, x1 = cx + sx/2;
        float y0 = cy - sy/2, y1 = cy + sy/2;
        float z0 = cz - sz/2, z1 = cz + sz/2;
        quad({x0,y0,z1},{x1,y0,z1},{x1,y1,z0},{x0,y1,z0}, cor);          // inclinada
        quad({x1,y0,z0},{x0,y0,z0},{x0,y1,z0},{x1,y1,z0}, cor);          // trás
        triangulo({x0,y0,z1},{x0,y0,z0},{x0,y1,z0}, cor);                // esquerda
        triangulo({x1,y0,z0},{x1,y0,z1},{x1,y1,z0}, cor);                // direita
        quad({x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}, cor);          // baixo
    }
    MeshData finalizar() { malha.calcularLimites(); return std::move(malha); }
};

} // namespace mf
