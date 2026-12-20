// MAPFORGE — testes de lógica no host (sem Android/OpenGL).
// Compilar: g++ -std=c++17 -O2 -o /tmp/mapforge_tests tests/host_tests.cpp && /tmp/mapforge_tests
#include "../editor/Terrain.h"
#include "../editor/Importers.h"
#include "../editor/Export.h"
#include <cstdio>
#include <cmath>
#include <algorithm>

static int falhas = 0;
#define CHECK(cond, nome) do { \
    if (cond) printf("[ok] %s\n", nome); \
    else { printf("[FALHOU] %s\n", nome); falhas++; } \
} while (0)

int main() {
    using namespace mf;
    // Terreno: esculpir levanta, pintar muda a cor, raycast acerta
    MapData mapa;
    Terrain terr; terr.mapa = &mapa;
    terr.inicializarPadrao();
    float antes = terr.alturaEm(0, 0);
    terr.esculpir(0, 0, 12, 2.0f, 0);
    CHECK(terr.alturaEm(0, 0) > antes + 0.5f, "esculpir levantar sobe o terreno");
    float alto = terr.alturaEm(0, 0);
    terr.esculpir(0, 0, 12, 2.0f, 1);
    CHECK(terr.alturaEm(0, 0) < alto, "esculpir abaixar desce o terreno");
    int pn = mapa.pinturaN;
    auto pixel = [&](float x, float z) {
        int i = (int)((x + 64) / 128.0f * (pn - 1));
        int j = (int)((z + 64) / 128.0f * (pn - 1));
        return &mapa.pintura[(j * pn + i) * 4];
    };
    uint8_t rAntes = pixel(40, -40)[0];
    terr.pintarCirculo(40, -40, 10, indiceMaterial("lava"), 1.0f);
    CHECK(pixel(40, -40)[0] > rAntes + 40, "pintar lava deixa o pixel vermelho");
    Vec3 ponto;
    Ray raio{{0, 80, 0}, {0, -1, 0}};
    CHECK(terr.raycast(raio, ponto) && std::fabs(ponto.y - terr.alturaEm(0, 0)) < 0.5f,
          "raycast acerta o terreno");

    // OBJ
    CustomMesh mesh; std::string erro;
    std::string obj = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3\nf 1 3 4\n";
    CHECK(importarObj(obj, "quad", mesh, erro) && mesh.idx.size() == 6, "parser OBJ (2 triangulos)");

    // STL ASCII
    std::string stl = "solid t\n facet normal 0 0 1\n  outer loop\n"
                      "   vertex 0 0 0\n   vertex 1 0 0\n   vertex 0 1 0\n"
                      "  endloop\n endfacet\nendsolid t\n";
    std::vector<uint8_t> stlBytes(stl.begin(), stl.end());
    CHECK(importarStl(stlBytes, "tri", mesh, erro) && mesh.idx.size() == 3, "parser STL ASCII (1 triangulo)");

    // STL binário
    std::vector<uint8_t> bin(84 + 50, 0);
    uint32_t ntri = 1; memcpy(bin.data() + 80, &ntri, 4);
    float verts[9] = {0,0,0, 2,0,0, 0,2,0};
    memcpy(bin.data() + 84 + 12, verts, 36);
    CHECK(importarStl(bin, "tri2", mesh, erro) && mesh.idx.size() == 3, "parser STL binario");

    // Round-trip JSON completo
    MapObject o; o.id = mapa.proximoId++; o.tipo = "casa"; o.nome = "Casa Teste";
    o.pos = {5, 0, -7}; o.rot = {0, 45, 0}; o.escala = {2, 2, 2};
    o.textura = "tijolo";
    mapa.objetos.push_back(o);
    MapObject sp; sp.id = mapa.proximoId++; sp.tipo = "spawn"; sp.nome = "Spawn";
    sp.pos = {0, 0, 18};
    mapa.objetos.push_back(sp);
    mapa.ambiente.hora = 17.5f;
    std::string json = mapaParaJson(mapa);
    MapData lido;
    CHECK(mapaDeJson(json, lido), "JSON le de volta");
    CHECK(lido.objetos.size() == 2 && lido.objetos[0].nome == "Casa Teste" &&
          std::fabs(lido.objetos[0].escala.x - 2) < 0.01f, "JSON preserva objetos");
    CHECK(lido.alturas.size() == mapa.alturas.size() &&
          std::fabs(lido.alturas[100] - mapa.alturas[100]) < 0.01f, "JSON preserva terreno");
    CHECK(lido.pintura.size() == mapa.pintura.size(), "JSON preserva pintura");
    CHECK(std::fabs(lido.ambiente.hora - 17.5f) < 0.01f, "JSON preserva ambiente");

    // Export Lua
    std::string lua = exportarLua(mapa);
    CHECK(lua.find("SpawnLocation") != std::string::npos, "Lua tem SpawnLocation");
    CHECK(lua.find("ClockTime") != std::string::npos, "Lua tem Lighting/ClockTime");
    CHECK(lua.find("Terreno") != std::string::npos, "Lua tem terreno");
    CHECK(lua.find("Enum.Material.Brick") != std::string::npos, "Lua mapeia material tijolo");

    // PNG
    uint8_t px[4 * 4 * 4];
    memset(px, 200, sizeof px);
    auto png = codificarPng(px, 4, 4);
    CHECK(png.size() > 8 && png[0] == 137 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G',
          "codificador PNG gera cabecalho valido");

    // Gerador de presets: ilha tem centro alto e borda submersa; deterministico
    {
        MapData m2; Terrain t2; t2.mapa = &m2;
        m2.alturas.assign(m2.terrenoN * m2.terrenoN, 0);
        m2.pintura.assign(m2.pinturaN * m2.pinturaN * 4, 255);
        float agua = t2.gerarPreset(0, 42);
        CHECK(t2.alturaEm(0, 0) > agua + 2, "gerador Ilha: centro acima da agua");
        CHECK(t2.alturaEm(-60, -60) < agua, "gerador Ilha: canto submerso");
        std::vector<float> copia = m2.alturas;
        t2.gerarPreset(0, 42);
        CHECK(copia == m2.alturas, "gerador deterministico pela seed");
        t2.gerarPreset(0, 99);
        CHECK(copia != m2.alturas, "seed diferente gera terreno diferente");
        float aguaMont = t2.gerarPreset(1, 7);
        float maxH = *std::max_element(m2.alturas.begin(), m2.alturas.end());
        CHECK(maxH > 16, "gerador Montanhas: picos altos");
        (void)aguaMont;
        t2.gerarPreset(2, 7);
        CHECK(t2.alturaEm(0, -50) < t2.alturaEm(-55, -50), "gerador Vale: fundo mais baixo que a parede");
        t2.gerarPreset(3, 7);
        float maxP = *std::max_element(m2.alturas.begin(), m2.alturas.end());
        float minP = *std::min_element(m2.alturas.begin(), m2.alturas.end());
        CHECK(maxP - minP < 9, "gerador Planicie: relevo suave");
        // pintura automatica rodou (nem tudo branco)
        bool pintou = false;
        for (size_t i = 0; i + 2 < m2.pintura.size(); i += 4)
            if (m2.pintura[i] != 255 || m2.pintura[i+1] != 255) { pintou = true; break; }
        CHECK(pintou, "pintura automatica preenche o mapa");
    }
    // Pincel quadrado/plato/caminho
    {
        MapData m3; Terrain t3; t3.mapa = &m3;
        m3.alturas.assign(m3.terrenoN * m3.terrenoN, 0);
        m3.pintura.assign(m3.pinturaN * m3.pinturaN * 4, 255);
        t3.esculpir(0, 0, 10, 2.0f, 0, 0, 1, 0.0f); // quadrado, borda dura
        CHECK(t3.alturaEm(8, 8) > 0.5f, "pincel quadrado atinge o canto");
        CHECK(std::fabs(t3.alturaEm(14, 0)) < 0.01f, "pincel nao vaza do raio");
        for (auto& h : m3.alturas) h = 3.1f;
        t3.esculpir(0, 0, 14, 1.0f, 4); // plato
        CHECK(std::fabs(t3.alturaEm(0, 0) - 2.5f) < 0.35f, "plato quantiza em degrau");
        for (int j = 0; j < m3.terrenoN; j++)
            for (int i = 0; i < m3.terrenoN; i++)
                m3.alturas[j * m3.terrenoN + i] = (i % 2) ? 6.0f : 0.0f;
        float antesVar = std::fabs(t3.alturaEm(2, 0) - t3.alturaEm(0, 0));
        t3.suavizarCaminho(0, 0, 12);
        float depoisVar = std::fabs(t3.alturaEm(2, 0) - t3.alturaEm(0, 0));
        CHECK(depoisVar < antesVar, "caminho nivela o terreno sob o pincel");
    }

    printf(falhas == 0 ? "\nTODOS OS TESTES PASSARAM\n" : "\n%d TESTE(S) FALHARAM\n", falhas);
    return falhas ? 1 : 0;
}
