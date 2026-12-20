// MAPFORGE — testes de lógica no host (sem Android/OpenGL).
// Compilar: g++ -std=c++17 -O2 -o /tmp/mapforge_tests tests/host_tests.cpp && /tmp/mapforge_tests
#include "../editor/Terrain.h"
#include "../editor/Importers.h"
#include "../editor/Export.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <sstream>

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


    // ======================= v1.2.0: novos testes =======================
    // --- Math: inversa afim, raio em caixa orientada, quaternion ---
    {
        Mat4 mdl = Mat4::compose({3, 1, -2}, {20, 70, 15}, {2, 1.5f, 0.5f});
        Mat4 inv = inversaAfim(mdl);
        Mat4 id = Mat4::multiply(mdl, inv);
        float erro = 0; for (int i = 0; i < 16; i++) erro = std::max(erro, std::fabs(id.m[i] - (i % 5 == 0 ? 1.0f : 0.0f)));
        CHECK(erro < 1e-4f, "inversa afim: M * M^-1 = identidade");
        // caixa longa em X girada 90 graus em Y vira longa em Z
        Mat4 giro = Mat4::compose({0, 0, 0}, {0, 90, 0}, {1, 1, 1});
        Ray r1{{0, 0.5f, 6}, {0, 0, -1}};   // vem de +Z em direcao ao centro
        CHECK(rayCaixaOrientada(r1, giro, {-5, 0, -0.5f}, {5, 1, 0.5f}) > 0, "OBB: caixa girada e atingida onde agora esta");
        CHECK(rayAabb(r1, {-5, 0, -0.5f}, {5, 1, 0.5f}) >= 0, "AABB sem rotacao tambem acerta (centro)");
        Ray r2{{4, 0.5f, 6}, {0, 0, -1}};   // x=4: so a caixa NAO girada cobre
        CHECK(rayCaixaOrientada(r2, giro, {-5, 0, -0.5f}, {5, 1, 0.5f}) < 0, "OBB: nao acerta onde a caixa girada nao esta");
        Quat q = quatEulerYXZ({25, 60, -40});
        // rotaciona (1,2,3) pelo quaternion e compara com a matriz compose
        Mat4 rot = Mat4::compose({0,0,0}, {25, 60, -40}, {1,1,1});
        Vec3 pm = rot.transformPoint({1, 2, 3});
        Vec3 v{1, 2, 3}, u{q.x, q.y, q.z};
        Vec3 t = cross(u, v) * 2.0f; Vec3 pq = v + t * q.w + cross(u, t);
        CHECK((pm - pq).length() < 1e-3f, "quaternion Y*X*Z = Mat4::compose");
    }
    // --- JSON endurecido: lixo nunca trava nem derruba ---
    {
        MapData lixo; std::string ruim;
        ruim = "{\"formato\":\"mapforge\",\"terrenoN\":3,\"terrenoTamanho\":10,\"alturas\":[1,2,x,y,z,";
        CHECK(!mapaDeJson(ruim, lixo), "JSON truncado/corrompido e rejeitado sem travar");
        MapData m1; Terrain t1; t1.mapa = &m1; t1.inicializarPadrao();
        std::string bom = mapaParaJson(m1);
        std::string quebrado = bom.substr(0, bom.size() / 2);
        MapData l2; CHECK(!mapaDeJson(quebrado, l2), "JSON cortado ao meio e rejeitado");
        // pintura com tamanho errado e NaN/escala zero sao corrigidos
        MapData m2; Terrain t2; t2.mapa = &m2; t2.inicializarPadrao();
        MapObject o; o.id = 1; o.tipo = "caixa"; o.nome = "c"; o.escala = {0, 1, 1}; m2.objetos.push_back(o);
        MapObject a; a.id = 2; a.tipo = "asset"; a.nome = "a"; a.asset = 7; m2.objetos.push_back(a);
        m2.pintura.resize(100);
        MapData l3;
        CHECK(mapaDeJson(mapaParaJson(m2), l3), "JSON com pintura curta ainda carrega");
        CHECK(l3.pintura.size() == (size_t)l3.pinturaN * l3.pinturaN * 4, "pintura invalida e reconstruida");
        CHECK(l3.objetos[0].escala.x == 1.0f, "escala zero vira 1");
        CHECK(l3.objetos[1].asset == -1, "indice de asset invalido e limpo");
        CHECK(l3.proximoId > 2, "proximoId acima do maior id");
        // sombras persistem
        MapData m4 = m1; m4.ambiente.sombras = false; MapData l4;
        mapaDeJson(mapaParaJson(m4), l4);
        CHECK(!l4.ambiente.sombras, "JSON preserva a opcao de sombras");
    }
    // --- Terreno: ruido, suavizar tudo, erosao, resolucao ---
    {
        MapData mm; Terrain tt; tt.mapa = &mm;
        mm.alturas.assign(mm.terrenoN * mm.terrenoN, 0.0f);
        mm.pintura.assign(mm.pinturaN * mm.pinturaN * 4, 255);
        tt.esculpir(0, 0, 14, 1.0f, 5, 0, 0, 0.5f);
        float minH = 1e9f, maxH = -1e9f;
        for (float h : mm.alturas) { minH = std::min(minH, h); maxH = std::max(maxH, h); }
        CHECK(maxH > 0.1f && minH < -0.1f, "pincel de ruido sobe e desce o relevo");
        CHECK(std::fabs(tt.alturaEm(40, 40)) < 1e-6f, "pincel de ruido nao vaza fora do raio");
        // erosao: espigao vira talude e conserva a massa
        std::fill(mm.alturas.begin(), mm.alturas.end(), 0.0f);
        int c = mm.terrenoN / 2;
        mm.alturas[c * mm.terrenoN + c] = 30.0f;
        double massaAntes = 0; for (float h : mm.alturas) massaAntes += h;
        tt.erodir(300, 30.0f, 0.6f);
        double massaDepois = 0; for (float h : mm.alturas) massaDepois += h;
        CHECK(std::fabs(massaAntes - massaDepois) < 0.05, "erosao conserva a massa");
        CHECK(mm.alturas[c * mm.terrenoN + c] < 12.0f, "erosao derruba o espigao");
        float talude = std::tan(deg2rad(30.0f)) * tt.passo();
        float maiorDeg = 0;
        for (int j = 0; j < mm.terrenoN; j++) for (int i = 0; i + 1 < mm.terrenoN; i++)
            maiorDeg = std::max(maiorDeg, std::fabs(mm.alturas[j*mm.terrenoN+i] - mm.alturas[j*mm.terrenoN+i+1]));
        CHECK(maiorDeg < talude * 1.6f, "erosao deixa encostas perto do angulo de repouso");
        // resolucao: sobe para 129 sem perder o relevo

        mm.terrenoN = 65; mm.alturas.assign(65 * 65, 0.0f);
        tt.esculpir(0, 0, 20, 3.0f, 0);
        float centroAntes = tt.alturaEm(0, 0), bordaAntes = tt.alturaEm(30, 10);
        CHECK(tt.redimensionar(129) && mm.terrenoN == 129 && mm.alturas.size() == 129u * 129u, "redimensionar terreno para 129");
        CHECK(std::fabs(tt.alturaEm(0, 0) - centroAntes) < 0.1f && std::fabs(tt.alturaEm(30, 10) - bordaAntes) < 0.1f,
              "resolucao nova preserva o relevo");
        CHECK(tt.redimensionar(65) && std::fabs(tt.alturaEm(0, 0) - centroAntes) < 0.15f, "voltar a 65 preserva o relevo");
        uint8_t r0 = mm.pintura[(100 * mm.pinturaN + 100) * 4];
        tt.redimensionarPintura(512);
        CHECK(mm.pinturaN == 512 && mm.pintura.size() == 512u * 512u * 4, "pintura vai para 512");
        CHECK(mm.pintura[(200 * 512 + 200) * 4] == r0, "pintura reamostrada mantem a cor");
        float antesSuave = 0, depoisSuave = 0;
        for (int i = 0; i + 1 < 65; i++) antesSuave += std::fabs(mm.alturas[30*65+i] - mm.alturas[30*65+i+1]);
        tt.suavizarTudo(2, 0.8f);
        for (int i = 0; i + 1 < 65; i++) depoisSuave += std::fabs(mm.alturas[30*65+i] - mm.alturas[30*65+i+1]);
        CHECK(depoisSuave <= antesSuave + 1e-4f, "suavizar tudo nao aumenta a aspereza");
    }
    // --- Importadores: GLB real (min/max nos accessors, nos, stride, indices u16, cores) ---
    {
        auto f32 = [](std::vector<uint8_t>& b, float v) { uint8_t t[4]; memcpy(t, &v, 4); b.insert(b.end(), t, t + 4); };
        auto u16 = [](std::vector<uint8_t>& b, uint16_t v) { b.push_back((uint8_t)v); b.push_back((uint8_t)(v >> 8)); };
        // buffer: posicoes INTERCALADAS com normais (stride 24) de um triangulo + indices u16
        std::vector<uint8_t> bin;
        float tri[3][3] = {{0,0,0},{1,0,0},{0,1,0}};
        for (auto& p : tri) { for (float c : p) f32(bin, c); f32(bin, 0); f32(bin, 0); f32(bin, 1); }
        size_t offIdx = bin.size(); u16(bin, 0); u16(bin, 1); u16(bin, 2); u16(bin, 0); // +pad
        std::string js =
            "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}],"
            "\"nodes\":[{\"mesh\":0,\"translation\":[0,0,0]},{\"children\":[2],\"translation\":[10,0,0]},{\"mesh\":0,\"scale\":[1,1,1]}],"
            "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,0,0,1]}}],"
            "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2,\"material\":0}]}],"
            "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"max\":[1,1,0],\"min\":[0,0,0]},"
            "{\"bufferView\":0,\"byteOffset\":12,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
            "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
            "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":72,\"byteStride\":24},{\"buffer\":0,\"byteOffset\":" +
            std::to_string(offIdx) + ",\"byteLength\":6}],\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]}";
        while (js.size() % 4) js += ' ';
        while (bin.size() % 4) bin.push_back(0);
        std::vector<uint8_t> glb = {'g','l','T','F'};
        auto u32 = [&](uint32_t v) { glb.insert(glb.end(), {(uint8_t)v,(uint8_t)(v>>8),(uint8_t)(v>>16),(uint8_t)(v>>24)}); };
        u32(2); u32((uint32_t)(12 + 8 + js.size() + 8 + bin.size()));
        u32((uint32_t)js.size()); u32(0x4E4F534Au); glb.insert(glb.end(), js.begin(), js.end());
        u32((uint32_t)bin.size()); u32(0x004E4942u); glb.insert(glb.end(), bin.begin(), bin.end());
        CustomMesh g; std::string er;
        bool ok = importarGlb(glb, "tri", g, er);
        CHECK(ok, "GLB com min/max, stride e indices u16 importa");
        CHECK(g.idx.size() == 6 && g.pos.size() == 18, "GLB: 2 instancias (um no filho) = 2 triangulos");
        float larg = g.mx.x - g.mn.x, alt = g.mx.y - g.mn.y;
        CHECK(alt > 0.1f && larg / alt > 8.0f, "GLB respeita a translacao dos nos (11:1)");
        CHECK(g.cor.size() == 18 && g.cor[0] > 0.9f && g.cor[1] < 0.1f, "GLB le a cor base do material (vermelho)");
        CHECK(g.norm.size() == g.pos.size() && std::fabs(g.norm[2] - 1.0f) < 0.01f, "GLB le normais intercaladas");
        std::vector<uint8_t> cortado(glb.begin(), glb.begin() + 30);
        CHECK(!importarGlb(cortado, "x", g, er), "GLB truncado e rejeitado");
    }
    // --- Simplificacao por agrupamento + OBJ com cor ---
    {
        CustomMesh gr; int N = 300;
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
            gr.pos.insert(gr.pos.end(), {(float)i, std::sin(i * 0.1f) * std::cos(j * 0.1f) * 5, (float)j});
            gr.norm.insert(gr.norm.end(), {0, 1, 0}); gr.uv.insert(gr.uv.end(), {i / (float)N, j / (float)N});
        }
        for (int j = 0; j < N - 1; j++) for (int i = 0; i < N - 1; i++) {
            uint32_t a = j * N + i, b = a + 1, c = a + N, d = c + 1; gr.idx.insert(gr.idx.end(), {a, c, b, b, c, d});
        }
        size_t antes = gr.idx.size() / 3;
        simplificar(gr, 60000);
        CHECK(antes > 150000 && gr.idx.size() / 3 <= 60000 && gr.idx.size() / 3 > 5000, "simplificar reduz 178k tri para <= 60k mantendo malha");
        float xmax = -1e9f; for (size_t i = 0; i + 2 < gr.pos.size(); i += 3) xmax = std::max(xmax, gr.pos[i]);
        CHECK(xmax > 280.0f, "simplificar preserva a silhueta (sem buracos nas bordas)");
        CustomMesh ob; std::string e2;
        std::string objCor = "v 0 0 0 1 0 0\nv 1 0 0 0 1 0\nv 0 1 0 0 0 1\nf 1 2 3\n";
        CHECK(importarObj(objCor, "c", ob, e2) && ob.cor.size() == 9, "OBJ le cor por vertice (v x y z r g b)");
    }
    // --- Exportadores: Lua com Terrain real, GLB (ida e volta), OBJ ---
    {
        MapData mx; Terrain tx; tx.mapa = &mx; tx.inicializarPadrao();
        tx.pintarCirculo(-30, -30, 14, indiceMaterial("lava"), 1.0f);
        auto addObj = [&](const char* tipo, float x, float z, bool cor = false) {
            MapObject o; o.id = mx.proximoId++; o.tipo = tipo; o.nome = std::string("N ") + tipo; o.pos = {x, 0, z}; o.rot = {0, 33, 0};
            if (cor) { o.usarCor = true; o.cor = {0.9f, 0.2f, 0.2f, 1}; }
            mx.objetos.push_back(o); };
        addObj("arvore", 10, 10); addObj("casa", -10, 20, true); addObj("torre", 30, 0); addObj("rampa", 0, -20);
        CustomMesh am; std::string e3;
        importarObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", "tri", am, e3); mx.assets.push_back(am);
        { MapObject o; o.id = mx.proximoId++; o.tipo = "asset"; o.asset = 0; o.nome = "Meu Asset"; o.pos = {-20, 0, -5}; mx.objetos.push_back(o); }
        std::string lua = exportarLua(mx);
        CHECK(lua.find("terreno:FillBlock") != std::string::npos && lua.find("workspace.Terrain") != std::string::npos, "Lua usa Terrain real (FillBlock)");
        CHECK(lua.find("CrackedLava") != std::string::npos, "Lua mapeia a pintura de lava para CrackedLava");
        CHECK(lua.find("MODELOS[\"arvore\"]") != std::string::npos && lua.find("MODELOS[\"casa\"]") != std::string::npos, "Lua gera modelos de varias partes");
        CHECK(lua.find("MARCADOR_Meu Asset") != std::string::npos, "Lua mantem marcador de asset");
        CHECK(lua.find("Enum.Material.Water") != std::string::npos, "Lua preenche agua");
        int abre = 0, fecha = 0; for (char ch : lua) { if (ch == '{') abre++; if (ch == '}') fecha++; }
        CHECK(abre == fecha && abre > 10, "Lua: chaves balanceadas");
        CHECK(indiceMaterialPorCor(240, 90, 20) == indiceMaterial("lava"), "classificador de cor reconhece lava");
        CHECK(indiceMaterialPorCor(77, 158, 64) == indiceMaterial("grama"), "classificador de cor reconhece grama");
        // GLB ida e volta
        auto glb = exportarGlb(mx);
        CHECK(glb.size() > 1000 && memcmp(glb.data(), "glTF", 4) == 0, "GLB exportado tem cabecalho valido");
        { FILE* f = fopen("/tmp/mapforge_export_teste.glb", "wb"); if (f) { fwrite(glb.data(), 1, glb.size(), f); fclose(f); } }
        CustomMesh volta; std::string e4;
        CHECK(importarGlb(glb, "mapa", volta, e4), "GLB exportado reimporta com o nosso importador");
        CHECK(volta.idx.size() / 3 > 7000, "GLB reimportado tem terreno + objetos");
        CHECK(volta.cor.size() == volta.pos.size(), "GLB reimportado traz cor por vertice");
        std::string obj = exportarObj(mx);
        CHECK(obj.find("o Terreno") != std::string::npos && obj.find("o N_casa") != std::string::npos, "OBJ tem terreno e objetos");
        // todos os indices de face dentro do total de vertices
        size_t nv = 0, maiorIdx = 0; std::istringstream in(obj); std::string ln;
        while (std::getline(in, ln)) {
            if (ln.rfind("v ", 0) == 0) nv++;
            else if (ln.rfind("f ", 0) == 0) { size_t a, b, c; sscanf(ln.c_str(), "f %zu//%*zu %zu//%*zu %zu//%*zu", &a, &b, &c); maiorIdx = std::max({maiorIdx, a, b, c}); }
        }
        CHECK(maiorIdx <= nv && nv > 4000, "OBJ: indices de face validos");
    }

    printf(falhas == 0 ? "\nTODOS OS TESTES PASSARAM\n" : "\n%d TESTE(S) FALHARAM\n", falhas);
    return falhas ? 1 : 0;
}
