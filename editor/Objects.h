// MAPFORGE — biblioteca de objetos prontos, modelados em código (C++).
#pragma once
#include "../engine/Mesh.h"
#include <string>
#include <vector>

namespace mf {

struct ObjetoDef {
    const char* id;
    const char* nome;
    const char* categoria;
};

inline const std::vector<ObjetoDef>& bibliotecaObjetos() {
    static const std::vector<ObjetoDef> lista = {
        {"arvore",   "Arvore",   "Natureza"},
        {"palmeira", "Palmeira", "Natureza"},
        {"pinheiro", "Pinheiro", "Natureza"},
        {"pedra",    "Pedra",    "Natureza"},
        {"montanha", "Montanha", "Natureza"},
        {"cristal",  "Cristal",  "Natureza"},
        {"casa",     "Casa",     "Construcao"},
        {"parede",   "Parede",   "Construcao"},
        {"rampa",    "Rampa",    "Construcao"},
        {"caixa",    "Caixa",    "Construcao"},
        {"cerca",    "Cerca",    "Construcao"},
        {"torre",    "Torre",    "Construcao"},
        {"ponte",    "Ponte",    "Construcao"},
        {"barril",   "Barril",   "Construcao"},
        {"poste",    "Poste",    "Construcao"},
        {"spawn",    "Spawn",    "Jogo"},
        {"luz",      "Luz",      "Jogo"},
        {"part",     "Bloco",    "Jogo"},
    };
    return lista;
}

inline Color corHex(int r, int g, int b) { return {r/255.0f, g/255.0f, b/255.0f, 1}; }

// Constrói a malha de um objeto da biblioteca (origem na base, y para cima).
inline MeshData construirObjeto(const std::string& tipo) {
    MeshBuilder b;
    if (tipo == "arvore") {
        b.cilindro(0, 1.6f, 0, 0.42f, 3.2f, 8, corHex(101, 67, 33));
        b.esfera(0, 4.6f, 0, 2.0f, 7, 10, corHex(46, 125, 50));
        b.esfera(1.1f, 3.8f, 0.5f, 1.3f, 6, 8, corHex(56, 142, 60));
        b.esfera(-1.1f, 3.9f, -0.4f, 1.2f, 6, 8, corHex(39, 110, 44));
    } else if (tipo == "palmeira") {
        for (int i = 0; i < 5; i++)
            b.cilindro(i * 0.32f, 0.9f + i * 1.35f, 0, 0.34f - i * 0.03f, 1.5f, 7, corHex(141, 110, 72));
        float tx = 1.6f, ty = 7.6f;
        for (int i = 0; i < 7; i++) {
            float a = i * 6.2831853f / 7;
            float dx = std::cos(a), dz = std::sin(a);
            b.triangulo({tx, ty, 0}, {tx + dx * 3.0f, ty - 1.1f, dz * 3.0f},
                        {tx + dx * 0.6f - dz * 0.55f, ty + 0.35f, dz * 0.6f + dx * 0.55f},
                        corHex(46, 160, 67));
        }
        b.esfera(tx, ty - 0.45f, 0, 0.42f, 5, 7, corHex(121, 85, 45));
    } else if (tipo == "pinheiro") {
        b.cilindro(0, 1.0f, 0, 0.4f, 2.0f, 8, corHex(90, 60, 35));
        b.cone(0, 3.4f, 0, 2.3f, 3.6f, 9, corHex(27, 94, 52));
        b.cone(0, 5.6f, 0, 1.7f, 3.2f, 9, corHex(33, 112, 62));
        b.cone(0, 7.6f, 0, 1.1f, 2.8f, 9, corHex(40, 130, 72));
    } else if (tipo == "pedra") {
        b.esfera(0, 1.1f, 0, 1.7f, 6, 8, corHex(128, 130, 136));
        b.esfera(1.3f, 0.7f, 0.7f, 1.0f, 5, 7, corHex(110, 112, 118));
    } else if (tipo == "montanha") {
        b.cone(0, 6.0f, 0, 8.0f, 12.0f, 9, corHex(105, 100, 105));
        b.cone(0, 10.6f, 0, 2.6f, 3.4f, 9, corHex(240, 244, 250));
        b.cone(5.5f, 3.4f, 3.0f, 4.5f, 6.8f, 8, corHex(95, 92, 98));
    } else if (tipo == "cristal") {
        b.cone(0, 2.2f, 0, 1.0f, 4.4f, 6, corHex(150, 95, 235));
        b.cone(1.2f, 1.3f, 0.6f, 0.6f, 2.6f, 6, corHex(120, 70, 210));
        b.cone(-1.1f, 1.0f, -0.5f, 0.5f, 2.0f, 6, corHex(170, 120, 245));
    } else if (tipo == "casa") {
        b.caixa(0, 2.6f, 0, 10, 5.2f, 9, corHex(232, 222, 200), 2.0f);
        // telhado de duas águas
        b.quad({-5.6f,5.2f,5.1f},{5.6f,5.2f,5.1f},{5.6f,8.2f,0},{-5.6f,8.2f,0}, corHex(165, 70, 50), 2.0f);
        b.quad({5.6f,5.2f,-5.1f},{-5.6f,5.2f,-5.1f},{-5.6f,8.2f,0},{5.6f,8.2f,0}, corHex(150, 62, 44), 2.0f);
        b.triangulo({-5.0f,5.2f,4.5f},{5.0f,5.2f,4.5f},{0,8.2f,4.5f}, corHex(232, 222, 200));
        b.triangulo({5.0f,5.2f,-4.5f},{-5.0f,5.2f,-4.5f},{0,8.2f,-4.5f}, corHex(232, 222, 200));
        b.caixa(0, 1.7f, 4.56f, 1.8f, 3.4f, 0.15f, corHex(110, 72, 40));      // porta
        b.caixa(-3.0f, 3.1f, 4.56f, 1.8f, 1.8f, 0.15f, corHex(140, 200, 235)); // janela
        b.caixa(3.0f, 3.1f, 4.56f, 1.8f, 1.8f, 0.15f, corHex(140, 200, 235));
        b.caixa(3.4f, 7.6f, -2.0f, 1.1f, 2.6f, 1.1f, corHex(150, 90, 80));     // chaminé
    } else if (tipo == "parede") {
        b.caixa(0, 2.5f, 0, 8, 5, 1, corHex(190, 185, 178), 2.0f);
        b.caixa(0, 5.25f, 0, 8.4f, 0.5f, 1.3f, corHex(160, 155, 148));
    } else if (tipo == "rampa") {
        b.rampa(0, 1.5f, 0, 5, 3, 8, corHex(170, 168, 165));
    } else if (tipo == "caixa") {
        b.caixa(0, 1.5f, 0, 3, 3, 3, corHex(176, 132, 80), 1.0f);
        b.caixa(0, 1.5f, 1.53f, 3.06f, 0.5f, 0.08f, corHex(140, 102, 58));
        b.caixa(0, 1.5f, 1.53f, 0.5f, 3.06f, 0.08f, corHex(140, 102, 58));
    } else if (tipo == "cerca") {
        for (int i = 0; i < 5; i++)
            b.caixa(-2.7f + i * 1.35f, 1.2f, 0, 0.34f, 2.4f, 0.34f, corHex(150, 112, 70));
        b.caixa(0, 1.75f, 0, 6.2f, 0.4f, 0.22f, corHex(165, 125, 80));
        b.caixa(0, 0.75f, 0, 6.2f, 0.4f, 0.22f, corHex(165, 125, 80));
    } else if (tipo == "torre") {
        b.cilindro(0, 6.0f, 0, 3.0f, 12.0f, 10, corHex(168, 164, 158), 2.6f);
        b.cilindro(0, 12.6f, 0, 3.5f, 1.2f, 10, corHex(140, 136, 130));
        b.cone(0, 15.4f, 0, 3.9f, 4.6f, 10, corHex(90, 110, 170));
        b.caixa(0, 2.0f, 2.95f, 1.7f, 4.0f, 0.2f, corHex(90, 60, 38));
        b.caixa(0, 9.5f, 2.72f, 1.3f, 1.9f, 0.2f, corHex(255, 214, 120));
    } else if (tipo == "ponte") {
        b.caixa(0, 0.5f, 0, 14, 1.0f, 4, corHex(150, 112, 70), 3.0f);
        for (int i = 0; i < 6; i++) {
            float x = -6.2f + i * 2.5f;
            b.caixa(x, 1.6f, 1.85f, 0.32f, 1.4f, 0.32f, corHex(130, 96, 58));
            b.caixa(x, 1.6f, -1.85f, 0.32f, 1.4f, 0.32f, corHex(130, 96, 58));
        }
        b.caixa(0, 2.35f, 1.85f, 14, 0.3f, 0.3f, corHex(165, 125, 80));
        b.caixa(0, 2.35f, -1.85f, 14, 0.3f, 0.3f, corHex(165, 125, 80));
        b.caixa(-4.5f, -1.6f, 0, 1.2f, 3.4f, 3.4f, corHex(120, 118, 115));
        b.caixa(4.5f, -1.6f, 0, 1.2f, 3.4f, 3.4f, corHex(120, 118, 115));
    } else if (tipo == "barril") {
        b.cilindro(0, 1.4f, 0, 1.05f, 2.8f, 12, corHex(150, 104, 60));
        b.cilindro(0, 0.7f, 0, 1.12f, 0.28f, 12, corHex(80, 82, 88));
        b.cilindro(0, 2.1f, 0, 1.12f, 0.28f, 12, corHex(80, 82, 88));
    } else if (tipo == "poste") {
        b.cilindro(0, 3.4f, 0, 0.22f, 6.8f, 8, corHex(70, 72, 78));
        b.caixa(0.9f, 6.7f, 0, 2.0f, 0.24f, 0.24f, corHex(70, 72, 78));
        b.caixa(1.8f, 6.45f, 0, 0.8f, 0.3f, 0.55f, corHex(255, 226, 150));
    } else if (tipo == "spawn") {
        b.caixa(0, 0.35f, 0, 6, 0.7f, 6, corHex(90, 95, 105));
        b.caixa(0, 0.78f, 0, 5.2f, 0.16f, 5.2f, corHex(70, 170, 90));
        b.cilindro(0, 2.6f, 0, 0.16f, 3.6f, 6, corHex(220, 225, 230));
        b.cone(0, 4.9f, 0, 0.85f, 1.4f, 4, corHex(70, 170, 90));
    } else if (tipo == "luz") {
        b.cilindro(0, 1.5f, 0, 0.14f, 3.0f, 6, corHex(90, 92, 98));
        b.esfera(0, 3.4f, 0, 0.55f, 7, 10, corHex(255, 232, 170));
    } else { // part / bloco
        b.caixa(0, 1.5f, 0, 3, 3, 3, corHex(200, 202, 206));
    }
    return b.finalizar();
}

// Personagem simples do modo Play (passear/testar)
inline MeshData construirPersonagem() {
    MeshBuilder b;
    b.caixa(-0.28f, 0.75f, 0, 0.42f, 1.5f, 0.46f, corHex(55, 70, 110));   // perna E
    b.caixa(0.28f, 0.75f, 0, 0.42f, 1.5f, 0.46f, corHex(55, 70, 110));    // perna D
    b.caixa(0, 2.25f, 0, 1.15f, 1.5f, 0.62f, corHex(35, 40, 52));         // tronco
    b.caixa(-0.78f, 2.2f, 0, 0.36f, 1.35f, 0.4f, corHex(35, 40, 52));     // braço E
    b.caixa(0.78f, 2.2f, 0, 0.36f, 1.35f, 0.4f, corHex(35, 40, 52));      // braço D
    b.caixa(0, 3.45f, 0, 0.72f, 0.78f, 0.68f, corHex(232, 176, 138));     // cabeça
    b.caixa(0, 3.92f, 0, 0.8f, 0.24f, 0.74f, corHex(40, 42, 50));         // boné
    b.caixa(0, 3.82f, 0.55f, 0.7f, 0.1f, 0.45f, corHex(40, 42, 50));      // aba
    return b.finalizar();
}

} // namespace mf
