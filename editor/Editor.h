// MAPFORGE — editor de mapas (estado, cena, interface e toque).
// Interface profissional de ferramenta (Studio/Blender/Unity), tema isolado
// em Theme.h e ícones PNG open-source carregados de assets/icons/.
#pragma once
#include "../engine/Renderer.h"
#include "Objects.h"
#include "Importers.h"
#include "Export.h"
#include "Theme.h"
#include <functional>
#include <fstream>
#include <filesystem>
#include <unordered_map>
#include <algorithm>
#include <cstring>

namespace mf {

// Ponte com a plataforma (Android): seletor de arquivos, Downloads, diálogos.
struct Plataforma {
    std::function<void(const std::string& tipo)> abrirSeletor;   // asset|textura|mapa
    std::function<void(const std::string& caminho)> salvarDownloads;
    std::function<void(int id, const std::string& titulo, const std::string& inicial)> pedirTexto;
    std::function<void(const std::string& msg)> toast;
};

enum class Ferramenta { Mover, Pintar, Esculpir, Objetos, Ambiente };

class Editor {
public:
    Plataforma plat;
    std::string pastaArquivos; // diretório privado do app

    void inicializar(const std::string& pasta) {
        pastaArquivos = pasta;
        rend.inicializar();
        terreno.mapa = &mapa;
        // tenta restaurar o autosave; senão cria o mapa de exemplo
        if (!carregarArquivo(pastaArquivos + "/autosave.json", false)) {
            mapaLimpo();
        }
        reconstruirTerreno();
        atualizarAmbiente();
    }

    void redimensionar(int w, int h) {
        rend.largura = w; rend.altura = h;
        // UI em unidades logicas (base 720p): celular 1080p -> escala 1.5
        rend.uiEscala = clampf(h / 720.0f, 0.8f, 1.9f);
    }

    // Ícone PNG (assets/icons) entregue pela plataforma já decodificado
    void registrarIcone(const std::string& nome, const uint8_t* rgba, int w, int h) {
        icones[nome] = rend.criarTextura(rgba, w, h, false);
    }

    void importarAssetBytes(const std::string& nomeArquivo, const std::vector<uint8_t>& dados) {
        CustomMesh mesh; std::string erro;
        if (!importarAsset(dados, nomeArquivo, mesh, erro)) {
            avisar("Erro ao importar: " + erro);
            return;
        }
        mapa.assets.push_back(mesh);
        int idx = (int)mapa.assets.size() - 1;
        adicionarObjeto("asset", mesh.nome, idx);
        avisar("Asset importado: " + mesh.nome);
    }

    void importarTexturaPixels(const std::string& nome, const uint8_t* rgba, int w, int h) {
        // reduz para no máximo 512x512 (amostragem simples)
        int passo = 1;
        while (w / passo > 512 || h / passo > 512) passo++;
        MapData::ImgTex im; im.nome = nome; im.w = w / passo; im.h = h / passo;
        im.rgba.resize((size_t)im.w * im.h * 4);
        for (int j = 0; j < im.h; j++)
            for (int i = 0; i < im.w; i++)
                memcpy(&im.rgba[((size_t)j * im.w + i) * 4],
                       rgba + ((size_t)(j * passo) * w + i * passo) * 4, 4);
        for (auto& e : mapa.imagens) if (e.nome == nome) { e = im; goto fim; }
        mapa.imagens.push_back(im);
    fim:
        texImagens.erase("img:" + nome);
        avisar("Textura importada: " + nome);
        if (MapObject* o = selecionado()) { o->textura = "img:" + nome; }
    }

    void importarMapaJson(const std::string& conteudo) {
        MapData novo;
        if (mapaDeJson(conteudo, novo)) {
            mapa = std::move(novo);
            terreno.mapa = &mapa;
            terreno.alturasSujas = terreno.pinturaSuja = true;
            selId = -1; limparCaches();
            avisar("Mapa importado: " + mapa.nome);
        } else avisar("Arquivo de mapa invalido");
    }

    void textoRecebido(int id, const std::string& texto) {
        if (texto.empty()) return;
        if (id == 1) { mapa.nome = texto; avisar("Mapa: " + texto); }
        else if (id == 2) { if (auto* o = selecionado()) o->nome = texto; }
    }

    // ---------------- frame ----------------
    void frame(float dt) {
        rend.tempo += dt;
        if (terreno.alturasSujas) reconstruirTerreno();
        if (terreno.pinturaSuja) atualizarPintura();
        atualizarAmbiente();
        if (modoPlay) atualizarPlay(dt);
        atualizarParticulas(dt);
        desenharCena();
        desenharInterface(dt);
        rend.uiDesenhar();
        desenharIconesUi();
        if (avisoTempo > 0) avisoTempo -= dt;
        autosaveTimer += dt;
        if (autosaveTimer > 20.0f) { autosaveTimer = 0; salvarAutosave(); }
    }

private:
    Renderer rend;
    MapData mapa;
    Terrain terreno;
    Ferramenta ferramenta = Ferramenta::Mover;
    bool modoPlay = false;
    bool painelDireito = true;
    bool painelEsquerdo = true;
    float larguraEsq = tema::larguraPainelPadrao(); // abas redimensionaveis
    float larguraDir = tema::larguraPainelPadrao();
    bool menuExportar = false;
    bool menuMapas = false;
    int selId = -1;
    // câmera orbital
    float camYaw = 35, camPitch = 38, camDist = 85;
    Vec3 camAlvo{0, 2, 0};
    // pincel
    int materialSel = 0;
    int modoEsculpir = 0; // 0 levantar 1 abaixar 2 suavizar 3 achatar 4 plato
    float pincelRaio = 9, pincelForca = 0.55f, pincelSuavidade = 0.6f;
    int pincelForma = 0;  // 0 circular, 1 quadrado
    bool modoCaminho = false; // pintar caminho nivelando o terreno
    int geradorSeed = 7;
    int scatterQtd = 45;
    float scatterRaio = 46;
    uint32_t rngEstado = 123456789u;
    float rng01() { // xorshift deterministico p/ scatter
        rngEstado ^= rngEstado << 13; rngEstado ^= rngEstado >> 17; rngEstado ^= rngEstado << 5;
        return (rngEstado & 0xFFFFFF) / 16777216.0f;
    }
    // desfazer
    struct Snapshot {
        std::vector<float> alturas; std::vector<uint8_t> pintura; float nivelAgua = 0.6f;
        int terrenoN = 65, pinturaN = 256; std::vector<MapObject> objetos;
    };
    int abaTerreno = 0;            // 0 esculpir, 1 gerar
    bool snapGrade = false;        // arrastar objetos em passos de 1m
    float snapPasso = 1.0f;
    std::vector<Snapshot> desfazerPilha;
    std::vector<Snapshot> refazerPilha;
    // caches GPU
    GpuMesh malhaTerreno;
    GLuint texPintura = 0;
    std::unordered_map<std::string, GpuMesh> malhasObjetos;
    std::unordered_map<std::string, Vec3> limitesObjetos; // mn/mx empacotados por chave+":mn"
    std::unordered_map<int, GpuMesh> malhasAssets;
    std::unordered_map<std::string, GLuint> texImagens;
    std::unordered_map<std::string, GLuint> icones;
    GpuMesh malhaPersonagem;
    bool personagemPronto = false;
    // play
    Vec3 jogadorPos{0, 5, 18}, jogadorVel{0,0,0};
    float jogadorYaw = 180;
    Vec2 joystick{0,0};
    bool puloPedido = false;
    // partículas de clima
    std::vector<Vec3> particulas;
    // UI
    struct Hit { float x, y, w, h; std::function<void()> acao; std::function<void(float)> arrastar; };
    std::vector<Hit> hits;
    struct IconeUi { GLuint tex; float x, y, w, h; Color cor; };
    std::vector<IconeUi> iconesUi;
    std::string aviso;
    float avisoTempo = 0;
    float autosaveTimer = 0;
    float rolagemExplorer = 0, rolagemObjetos = 0, rolagemMateriais = 0;
    // toque
    struct Toque { int id = -1; float x = 0, y = 0, xIni = 0, yIni = 0; bool naUi = false; };
    std::vector<Toque> toques;
    int arrastandoObjeto = -1;
    Vec3 arrastoOffset{0,0,0};
    bool pintando = false;
    Vec3 ultimoPontoPincel{0,0,0};
    float pincaDist = 0;
    std::function<void(float)> sliderAtivo;
    float sliderX = 0, sliderW = 1;

    void avisar(const std::string& msg) {
        aviso = msg; avisoTempo = 3.2f;
        if (plat.toast) plat.toast(msg);
    }

    MapObject* selecionado() {
        for (auto& o : mapa.objetos) if (o.id == selId) return &o;
        return nullptr;
    }

    // Projeto novo LIMPO (direcao do Joao): terreno plano com grade, ceu,
    // luz e spawn. Nada de mapa de exemplo na tela inicial.
    void mapaLimpo() {
        mapa = MapData();
        terreno.mapa = &mapa;
        int n = mapa.terrenoN;
        mapa.alturas.assign(n * n, 0.0f);
        mapa.ambiente.nivelAgua = -3.0f; // agua abaixo do chao plano: mapa novo nasce seco
        int pn = mapa.pinturaN;
        mapa.pintura.assign(pn * pn * 4, 255);
        terreno.preencherMaterial(indiceMaterial("grama"));
        MapObject spawn; spawn.id = mapa.proximoId++;
        spawn.tipo = "spawn"; spawn.nome = "Spawn"; spawn.pos = {0, 0, 14};
        mapa.objetos.push_back(spawn);
        MapObject luz; luz.id = mapa.proximoId++;
        luz.tipo = "luz"; luz.nome = "Luz"; luz.pos = {8, 0, -6};
        mapa.objetos.push_back(luz);
        selId = -1;
        terreno.alturasSujas = terreno.pinturaSuja = true;
    }
    void abrirExemplo() {
        mapa = MapData();
        terreno.mapa = &mapa;
        terreno.inicializarPadrao();
        mapa.nome = "Exemplo";
        mapaExemplo();
        selId = -1;
        limparCaches();
        avisar("Mapa de exemplo aberto");
    }

    void mapaExemplo() {
        auto add = [&](const char* tipo, const char* nome, float x, float z, float rotY = 0, float esc = 1) {
            MapObject o; o.id = mapa.proximoId++; o.tipo = tipo; o.nome = nome;
            o.pos = {x, 0, z}; o.rot = {0, rotY, 0}; o.escala = {esc, esc, esc};
            mapa.objetos.push_back(o);
        };
        add("casa", "Casa", -14, -10, 25);
        add("arvore", "Arvore", -24, -2); add("arvore", "Arvore", -6, -20, 0, 1.2f);
        add("arvore", "Arvore", 6, -14); add("pinheiro", "Pinheiro", -30, -18, 0, 1.3f);
        add("pinheiro", "Pinheiro", 16, -24);
        add("palmeira", "Palmeira", 18, 12, 40); add("palmeira", "Palmeira", 34, 28, -30);
        add("palmeira", "Palmeira", 12, 30, 90);
        add("pedra", "Pedra", 2, 6); add("pedra", "Pedra", -18, 14, 0, 1.4f);
        add("cerca", "Cerca", -14, 2, 0); add("cerca", "Cerca", -8, 2, 0);
        add("caixa", "Caixa", -9, -4); add("barril", "Barril", -19, -5);
        add("poste", "Poste", -2, 16); add("luz", "Luz", -14, -2);
        add("spawn", "Spawn", 0, 18);
        add("torre", "Torre", -38, -34, 15);
        add("cristal", "Cristal", 30, -6);
    }

    void limparCaches() {
        desfazerPilha.clear(); refazerPilha.clear();
        for (auto& kv : malhasAssets) kv.second.liberar();
        malhasAssets.clear();
        for (auto& kv : texImagens) glDeleteTextures(1, &kv.second);
        texImagens.clear();
        reconstruirTerreno();
    }

    // ---------------- terreno / cena ----------------
    void reconstruirTerreno() {
        int n = mapa.terrenoN;
        MeshData m;
        m.vertices.reserve((size_t)n * n); m.indices.reserve((size_t)(n - 1) * (n - 1) * 6);
        float T = mapa.terrenoTamanho;
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                float x = -T/2 + i * terreno.passo();
                float z = -T/2 + j * terreno.passo();
                float h = mapa.alturas[j * n + i];
                Vec3 nrm = terreno.normalGrade(i, j);
                m.vertices.push_back({x, h, z, nrm.x, nrm.y, nrm.z,
                                      (x + T/2) / T, (z + T/2) / T, 1, 1, 1});
            }
        for (int j = 0; j < n - 1; j++)
            for (int i = 0; i < n - 1; i++) {
                uint32_t a = j * n + i, b = a + 1, c = a + n, d = c + 1;
                m.indices.insert(m.indices.end(), {a, c, b, b, c, d});
            }
        malhaTerreno.enviar(m);
        terreno.alturasSujas = false;
    }
    void atualizarPintura() {
        if (!texPintura) {
            texPintura = rend.criarTextura(mapa.pintura.data(), mapa.pinturaN, mapa.pinturaN, false);
        } else {
            rend.atualizarTextura(texPintura, mapa.pintura.data(), mapa.pinturaN, mapa.pinturaN);
        }
        terreno.pinturaSuja = false;
    }

    GLuint texturaDe(const std::string& id) {
        if (id.empty()) return 0;
        if (id.rfind("img:", 0) == 0) {
            auto it = texImagens.find(id);
            if (it != texImagens.end()) return it->second;
            std::string nome = id.substr(4);
            for (auto& im : mapa.imagens)
                if (im.nome == nome && im.w > 0) {
                    GLuint t = rend.criarTextura(im.rgba.data(), im.w, im.h);
                    texImagens[id] = t;
                    return t;
                }
            return 0;
        }
        return rend.texturaDoMaterial(id);
    }

    const GpuMesh& malhaDoObjeto(const MapObject& o, Vec3& mn, Vec3& mx) {
        if (o.tipo == "asset" && o.asset >= 0 && o.asset < (int)mapa.assets.size()) {
            auto it = malhasAssets.find(o.asset);
            if (it == malhasAssets.end()) {
                const auto& a = mapa.assets[o.asset];
                MeshData m;
                size_t nv = a.pos.size() / 3;
                for (size_t i = 0; i < nv; i++) {
                    float u = i * 2 < a.uv.size() ? a.uv[i*2] : 0;
                    float v = i * 2 + 1 < a.uv.size() ? a.uv[i*2+1] : 0;
                    m.vertices.push_back({a.pos[i*3], a.pos[i*3+1], a.pos[i*3+2],
                                          a.norm[i*3], a.norm[i*3+1], a.norm[i*3+2],
                                          u, v,
                                          a.cor.size() == nv * 3 ? a.cor[i*3] : 0.85f,
                                          a.cor.size() == nv * 3 ? a.cor[i*3+1] : 0.85f,
                                          a.cor.size() == nv * 3 ? a.cor[i*3+2] : 0.88f});
                }
                m.indices = a.idx;
                malhasAssets[o.asset].enviar(m);
                it = malhasAssets.find(o.asset);
            }
            mn = mapa.assets[o.asset].mn; mx = mapa.assets[o.asset].mx;
            return it->second;
        }
        auto it = malhasObjetos.find(o.tipo);
        if (it == malhasObjetos.end()) {
            MeshData m = construirObjeto(o.tipo);
            limitesObjetos[o.tipo + ":mn"] = m.mn;
            limitesObjetos[o.tipo + ":mx"] = m.mx;
            malhasObjetos[o.tipo].enviar(m);
            it = malhasObjetos.find(o.tipo);
        }
        mn = limitesObjetos[o.tipo + ":mn"];
        mx = limitesObjetos[o.tipo + ":mx"];
        return it->second;
    }

    float baseObjeto(const MapObject& o) {
        return (o.apoiar ? terreno.alturaEm(o.pos.x, o.pos.z) : 0.0f) + o.pos.y;
    }

    void atualizarAmbiente() {
        auto& amb = rend.amb;
        amb.hora = mapa.ambiente.hora;
        amb.brilho = mapa.ambiente.brilho;
        float ang = (mapa.ambiente.hora - 6.0f) / 12.0f * 3.14159265f; // nascer 6h, por 18h
        amb.dirSol = Vec3{std::cos(ang) * 0.75f, std::sin(ang), 0.35f}.normalized();
        float dia = clampf((amb.dirSol.y + 0.12f) / 0.37f, 0, 1);
        float porSol = clampf(1.0f - std::fabs(amb.dirSol.y) * 2.6f, 0, 1) * dia;
        amb.corSol = mixColor({0.25f,0.3f,0.5f,1}, {1.0f,0.96f,0.88f,1}, dia);
        amb.corSol = mixColor(amb.corSol, {1.0f,0.62f,0.38f,1}, porSol * 0.8f);
        amb.corAmbiente = mixColor({0.10f,0.12f,0.20f,1}, {0.42f,0.46f,0.52f,1}, dia);
        amb.corNevoa = mixColor({0.05f,0.07f,0.14f,1}, {0.72f,0.82f,0.92f,1}, dia);
        amb.corNevoa = mixColor(amb.corNevoa, {0.95f,0.62f,0.45f,1}, porSol * 0.55f);
        if (mapa.ambiente.clima == "vulcao") {
            amb.corNevoa = mixColor(amb.corNevoa, {0.35f,0.18f,0.14f,1}, 0.65f);
            amb.corAmbiente = mixColor(amb.corAmbiente, {0.4f,0.22f,0.18f,1}, 0.5f);
        }
        if (mapa.ambiente.clima == "chuva" || mapa.ambiente.clima == "neve") {
            amb.corNevoa = mixColor(amb.corNevoa, {0.55f,0.6f,0.66f,1}, 0.55f);
            amb.corSol = mixColor(amb.corSol, {0.6f,0.65f,0.72f,1}, 0.6f);
        }
        float nevoa = clampf(mapa.ambiente.nevoa, 0, 1);
        amb.nevoaFim = lerpf(420.0f, 130.0f, nevoa);
        amb.nevoaInicio = amb.nevoaFim * 0.35f;
    }

    Vec3 posCamera() {
        if (modoPlay) {
            float yaw = deg2rad(jogadorYaw), pitch = deg2rad(camPitch);
            Vec3 atras{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
            return jogadorPos + Vec3{0, 3.4f, 0} + atras * 13.0f;
        }
        float yaw = deg2rad(camYaw), pitch = deg2rad(camPitch);
        return camAlvo + Vec3{std::sin(yaw) * std::cos(pitch), std::sin(pitch),
                              std::cos(yaw) * std::cos(pitch)} * camDist;
    }
    Vec3 alvoCamera() { return modoPlay ? jogadorPos + Vec3{0, 3.0f, 0} : camAlvo; }

    Ray raioDaTela(float px, float py) {
        Vec3 olho = posCamera();
        Vec3 frente = (alvoCamera() - olho).normalized();
        Vec3 direita = cross(frente, {0,1,0}).normalized();
        Vec3 cima = cross(direita, frente);
        float aspecto = (float)rend.largura / std::max(1, rend.altura);
        float tanF = std::tan(deg2rad(55) * 0.5f);
        float nx = (px / rend.larguraUi() * 2 - 1) * aspecto * tanF;
        float ny = (1 - py / rend.alturaUi() * 2) * tanF;
        return {olho, (frente + direita * nx + cima * ny).normalized()};
    }

    void desenharCena() {
        Vec3 olho = posCamera();
        Vec3 frente = (alvoCamera() - olho).normalized();
        rend.frenteCam = frente;
        rend.direitaCam = cross(frente, {0,1,0}).normalized();
        rend.cimaCam = cross(rend.direitaCam, frente);
        float aspecto = (float)rend.largura / std::max(1, rend.altura);
        Mat4 vp = Mat4::multiply(Mat4::perspective(55, aspecto, 0.3f, 900.0f),
                                 Mat4::lookAt(olho, alvoCamera(), {0,1,0}));
        Frustum frustum; frustum.de(vp);
        // objetos visiveis (frustum + distancia): usados na passada de sombra e na principal
        struct Visivel { const MapObject* o; Mat4 modelo; const GpuMesh* malha; Vec3 mn, mx; };
        std::vector<Visivel> visiveis;
        visiveis.reserve(mapa.objetos.size());
        for (auto& o : mapa.objetos) {
            Vec3 mn, mx;
            const GpuMesh& m = malhaDoObjeto(o, mn, mx);
            Vec3 pos{o.pos.x, baseObjeto(o), o.pos.z};
            Mat4 modelo = Mat4::compose(pos, o.rot, o.escala);
            Vec3 centro = modelo.transformPoint((mn + mx) * 0.5f);
            float esc = std::max({std::fabs(o.escala.x), std::fabs(o.escala.y), std::fabs(o.escala.z)});
            float raio = (mx - mn).length() * 0.5f * esc;
            bool selecionadoAgora = (o.id == selId);
            if (!selecionadoAgora) {
                if ((centro - olho).length() - raio > rend.amb.nevoaFim * 1.1f) continue; // sumiu na nevoa
                if (!frustum.esferaVisivel(centro, raio)) continue;
            }
            visiveis.push_back({&o, modelo, &m, mn, mx});
        }
        // sombras em tempo real (so de dia; se o aparelho nao suportar, segue sem)
        rend.sombraAtiva = false;
        if (mapa.ambiente.sombras && rend.sombraOk && rend.amb.dirSol.y > 0.12f) {
            rend.comecarSombra({0, 2, 0}, mapa.terrenoTamanho * 0.72f);
            rend.desenharMalhaSombra(malhaTerreno, Mat4::identity());
            for (auto& v : mapa.objetos) {
                Vec3 mn, mx;
                const GpuMesh& m = malhaDoObjeto(v, mn, mx);
                rend.desenharMalhaSombra(m, Mat4::compose({v.pos.x, baseObjeto(v), v.pos.z}, v.rot, v.escala));
            }
            rend.terminarSombra();
        }
        rend.comecarFrame(vp, olho);
        // terreno
        if (!mapa.chaoTextura.empty()) {
            rend.desenharMalha(malhaTerreno, Mat4::identity(),
                               texturaDe(mapa.chaoTextura), {1,1,1,1}, mapa.chaoTexturaRep);
        } else {
            rend.desenharMalha(malhaTerreno, Mat4::identity(), texPintura, {1,1,1,1}, 1.0f);
        }
        // grade do editor
        if (!modoPlay && ferramenta == Ferramenta::Mover) desenharGrade();
        // objetos
        for (auto& v : visiveis) {
            const MapObject& o = *v.o;
            GLuint tex = texturaDe(o.textura);
            Color cor = o.usarCor ? o.cor : Color{1,1,1,1};
            float emissivo = (o.tipo == "luz" || o.textura == "neon" || o.textura == "lava") ? 0.55f : 0.0f;
            rend.desenharMalha(*v.malha, v.modelo, tex, cor, o.texturaRep, emissivo);
            if (o.id == selId && !modoPlay) desenharCaixaSelecao(o, v.mn, v.mx);
        }
        rend.desenharAgua(mapa.terrenoTamanho, mapa.ambiente.nivelAgua);
        // pincel
        if (!modoPlay && (ferramenta == Ferramenta::Pintar || ferramenta == Ferramenta::Esculpir)
            && pincelVisivel) {
            std::vector<Vec3> circulo;
            for (int i = 0; i < 40; i++) {
                float a0 = i * 6.2831853f / 40, a1 = (i + 1) * 6.2831853f / 40;
                auto formaPt = [&](float a, float r, float& ox, float& oz) {
                    if (pincelForma == 1) { // quadrado: projeta no perimetro
                        float c = std::cos(a), sn = std::sin(a);
                        float m = std::max(std::fabs(c), std::fabs(sn));
                        ox = pontoPincel.x + c / m * r; oz = pontoPincel.z + sn / m * r;
                    } else { ox = pontoPincel.x + std::cos(a) * r; oz = pontoPincel.z + std::sin(a) * r; }
                };
                float x0, z0, x1, z1;
                formaPt(a0, pincelRaio, x0, z0);
                formaPt(a1, pincelRaio, x1, z1);
                circulo.push_back({x0, terreno.alturaEm(x0, z0) + 0.25f, z0});
                circulo.push_back({x1, terreno.alturaEm(x1, z1) + 0.25f, z1});
            }
            rend.desenharLinhas(circulo, {1,1,1,0.85f});
            std::vector<Vec3> interno;
            for (int i = 0; i < 40; i++) {
                float a0 = i * 6.2831853f / 40, a1 = (i + 1) * 6.2831853f / 40;
                float r2 = pincelRaio * 0.55f;
                float x0 = pontoPincel.x + std::cos(a0) * r2;
                float z0 = pontoPincel.z + std::sin(a0) * r2;
                float x1 = pontoPincel.x + std::cos(a1) * r2;
                float z1 = pontoPincel.z + std::sin(a1) * r2;
                interno.push_back({x0, terreno.alturaEm(x0, z0) + 0.25f, z0});
                interno.push_back({x1, terreno.alturaEm(x1, z1) + 0.25f, z1});
            }
            rend.desenharLinhas(interno, {1,1,1,0.45f});
        }
        // personagem do Play
        if (modoPlay) {
            if (!personagemPronto) { malhaPersonagem.enviar(construirPersonagem()); personagemPronto = true; }
            Mat4 modelo = Mat4::compose(jogadorPos, {0, jogadorYaw + 180, 0}, {1,1,1});
            rend.desenharMalha(malhaPersonagem, modelo, 0, {1,1,1,1});
        }
        // partículas de clima
        if (!particulas.empty()) {
            bool neve = mapa.ambiente.clima == "neve";
            rend.desenharParticulas(particulas,
                neve ? Color{1,1,1,0.9f} : Color{0.65f,0.78f,0.95f,0.55f},
                neve ? 5.0f : 3.0f);
        }
    }
    bool pincelVisivel = false;
    Vec3 pontoPincel{0,0,0};

    void desenharGrade() {
        // grade do terreno acompanhando a altura
        std::vector<Vec3> linhas;
        float T = mapa.terrenoTamanho / 2;
        for (float v = -T; v <= T; v += 8) {
            for (float u = -T; u < T; u += 8) {
                linhas.push_back({v, terreno.alturaEm(v, u) + 0.15f, u});
                linhas.push_back({v, terreno.alturaEm(v, u + 8) + 0.15f, u + 8});
                linhas.push_back({u, terreno.alturaEm(u, v) + 0.15f, v});
                linhas.push_back({u + 8, terreno.alturaEm(u + 8, v) + 0.15f, v});
            }
        }
        rend.desenharLinhas(linhas, {1,1,1,0.13f});
        // grade infinita suave alem do terreno (chao do editor, y=-0.05)
        std::vector<Vec3> fora;
        float E = T * 3.2f;
        for (float v = -E; v <= E; v += 16) {
            if (std::fabs(v) <= T) {
                fora.push_back({v, -0.05f, -E}); fora.push_back({v, -0.05f, -T});
                fora.push_back({v, -0.05f, T});  fora.push_back({v, -0.05f, E});
                fora.push_back({-E, -0.05f, v}); fora.push_back({-T, -0.05f, v});
                fora.push_back({T, -0.05f, v});  fora.push_back({E, -0.05f, v});
            } else {
                fora.push_back({v, -0.05f, -E}); fora.push_back({v, -0.05f, E});
                fora.push_back({-E, -0.05f, v}); fora.push_back({E, -0.05f, v});
            }
        }
        rend.desenharLinhas(fora, {1,1,1,0.07f});
        // eixos centrais X (vermelho) e Z (azul), padrao das engines
        float y0 = terreno.alturaEm(0, 0) + 0.2f;
        rend.desenharLinhas({{-T, y0, 0}, {T, y0, 0}}, tema::eixoX());
        rend.desenharLinhas({{0, y0, -T}, {0, y0, T}}, tema::eixoZ());
    }

    void desenharCaixaSelecao(const MapObject& o, Vec3 mn, Vec3 mx) {
        Vec3 pos{o.pos.x, baseObjeto(o), o.pos.z};
        Mat4 modelo = Mat4::compose(pos, o.rot, o.escala);
        Vec3 cantos[8];
        int k = 0;
        for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) for (int l = 0; l < 2; l++)
            cantos[k++] = modelo.transformPoint({i ? mx.x : mn.x, j ? mx.y : mn.y, l ? mx.z : mn.z});
        // índice: i*4 + j*2 + l
        const int arestas[12][2] = {{0,4},{1,5},{2,6},{3,7},{0,2},{1,3},{4,6},{5,7},{0,1},{2,3},{4,5},{6,7}};
        std::vector<Vec3> linhas;
        for (auto& a : arestas) { linhas.push_back(cantos[a[0]]); linhas.push_back(cantos[a[1]]); }
        rend.desenharLinhas(linhas, tema::selecao3d());
        // gizmo de mover: setas X/Y/Z nas cores de eixo, tamanho proporcional
        // a distancia da camera (aprox. constante na tela)
        float g = camDist * 0.16f;
        Vec3 c = pos + Vec3{0, (mx.y - mn.y) * o.escala.y * 0.5f, 0};
        rend.desenharLinhas({c, c + Vec3{g, 0, 0}}, tema::eixoX());
        rend.desenharLinhas({c, c + Vec3{0, g, 0}}, tema::eixoY());
        rend.desenharLinhas({c, c + Vec3{0, 0, g}}, tema::eixoZ());
        float p = g * 0.16f;
        rend.desenharLinhas({c + Vec3{g,0,0}, c + Vec3{g-p, p*0.6f, 0},
                             c + Vec3{g,0,0}, c + Vec3{g-p, -p*0.6f, 0}}, tema::eixoX());
        rend.desenharLinhas({c + Vec3{0,g,0}, c + Vec3{p*0.6f, g-p, 0},
                             c + Vec3{0,g,0}, c + Vec3{-p*0.6f, g-p, 0}}, tema::eixoY());
        rend.desenharLinhas({c + Vec3{0,0,g}, c + Vec3{0, p*0.6f, g-p},
                             c + Vec3{0,0,g}, c + Vec3{0, -p*0.6f, g-p}}, tema::eixoZ());
    }

    void atualizarParticulas(float dt) {
        bool ativo = mapa.ambiente.clima == "chuva" || mapa.ambiente.clima == "neve";
        if (!ativo) { particulas.clear(); return; }
        Vec3 centro = alvoCamera();
        if (particulas.empty()) {
            particulas.resize(700);
            for (auto& p : particulas)
                p = {centro.x + (ruido2d((int)(&p - &particulas[0]), 1) - 0.5f) * 90,
                     centro.y + ruido2d((int)(&p - &particulas[0]), 2) * 40,
                     centro.z + (ruido2d((int)(&p - &particulas[0]), 3) - 0.5f) * 90};
        }
        float queda = mapa.ambiente.clima == "neve" ? 4.5f : 34.0f;
        for (size_t i = 0; i < particulas.size(); i++) {
            auto& p = particulas[i];
            p.y -= queda * dt;
            if (mapa.ambiente.clima == "neve") p.x += std::sin(rend.tempo * 1.6f + i) * dt * 1.6f;
            if (p.y < terreno.alturaEm(p.x, p.z)) {
                p.x = centro.x + (ruido2d((int)i, (int)(rend.tempo * 10)) - 0.5f) * 90;
                p.z = centro.z + (ruido2d((int)i, 77 + (int)(rend.tempo * 10)) - 0.5f) * 90;
                p.y = centro.y + 34;
            }
        }
    }

    void atualizarPlay(float dt) {
        float yaw = deg2rad(jogadorYaw);
        Vec3 frente{-std::sin(yaw), 0, -std::cos(yaw)};
        Vec3 direita{std::cos(yaw), 0, -std::sin(yaw)};
        Vec3 mov = frente * (-joystick.y) + direita * joystick.x;
        float vel = 13.0f;
        jogadorPos += mov * (vel * dt);
        float T = mapa.terrenoTamanho / 2 - 1;
        jogadorPos.x = clampf(jogadorPos.x, -T, T);
        jogadorPos.z = clampf(jogadorPos.z, -T, T);
        float chao = std::max(terreno.alturaEm(jogadorPos.x, jogadorPos.z),
                              mapa.ambiente.nivelAgua - 1.2f);
        jogadorVel.y -= 30.0f * dt;
        jogadorPos.y += jogadorVel.y * dt;
        if (jogadorPos.y <= chao) {
            jogadorPos.y = chao;
            jogadorVel.y = 0;
            if (puloPedido) { jogadorVel.y = 12.5f; puloPedido = false; }
        }
    }

    // ---------------- ações do editor ----------------
    Snapshot tirarSnapshot() {
        return {mapa.alturas, mapa.pintura, mapa.ambiente.nivelAgua, mapa.terrenoN, mapa.pinturaN, mapa.objetos};
    }
    void restaurarSnapshot(Snapshot& sn) {
        mapa.terrenoN = sn.terrenoN; mapa.pinturaN = sn.pinturaN;
        mapa.alturas = std::move(sn.alturas);
        mapa.pintura = std::move(sn.pintura);
        mapa.ambiente.nivelAgua = sn.nivelAgua;
        mapa.objetos = std::move(sn.objetos);
        if (!selecionado()) selId = -1;
        terreno.alturasSujas = terreno.pinturaSuja = true;
    }
    // Desfazer cobre terreno, pintura, agua E objetos (adicionar/apagar/mover/girar/escalar)
    void empurrarDesfazer() {
        refazerPilha.clear();
        desfazerPilha.push_back(tirarSnapshot());
        if (desfazerPilha.size() > 24) desfazerPilha.erase(desfazerPilha.begin());
    }
    void desfazer() {
        if (desfazerPilha.empty()) { avisar("Nada para desfazer"); return; }
        refazerPilha.push_back(tirarSnapshot());
        Snapshot sn = std::move(desfazerPilha.back());
        desfazerPilha.pop_back();
        restaurarSnapshot(sn);
        avisar("Desfeito");
    }
    void refazer() {
        if (refazerPilha.empty()) { avisar("Nada para refazer"); return; }
        desfazerPilha.push_back(tirarSnapshot());
        Snapshot sn = std::move(refazerPilha.back());
        refazerPilha.pop_back();
        restaurarSnapshot(sn);
        avisar("Refeito");
    }

    void adicionarObjeto(const std::string& tipo, const std::string& nome, int asset = -1) {
        empurrarDesfazer();
        MapObject o;
        o.id = mapa.proximoId++;
        o.tipo = tipo; o.nome = nome; o.asset = asset;
        // nasce na frente da câmera, no centro da vista
        Vec3 p;
        Ray r = raioDaTela(rend.larguraUi() / 2.0f, rend.alturaUi() / 2.0f);
        if (terreno.raycast(r, p)) { o.pos = {p.x, 0, p.z}; }
        else o.pos = {camAlvo.x, 0, camAlvo.z};
        mapa.objetos.push_back(o);
        selId = o.id;
        ferramenta = Ferramenta::Mover;
    }

    // Troca a resolucao da grade (e da pintura) mantendo o relevo; desfazer volta ao tamanho antigo
    void definirResolucao(int n) {
        if (mapa.terrenoN == n) return;
        empurrarDesfazer();
        terreno.redimensionar(n);
        terreno.redimensionarPintura(n <= 65 ? 256 : 512);
        avisar("Terreno " + std::to_string(n) + "x" + std::to_string(n) + " (pintura " + std::to_string(mapa.pinturaN) + ")");
    }

    void gerarTerrenoPreset(int tipo) {
        empurrarDesfazer();
        mapa.ambiente.nivelAgua = terreno.gerarPreset(tipo, geradorSeed);
        mapa.chaoTextura.clear();
        const char* nomes[] = {"Ilha", "Montanhas", "Vale", "Planicie"};
        avisar(std::string("Terreno gerado: ") + nomes[tipo] +
               " (seed " + std::to_string(geradorSeed) + ")");
        geradorSeed += 17; // proximo clique gera variacao nova
        salvarAutosave();
    }

    // Espalha objetos de natureza ao redor do centro da camera
    void espalharObjetos(int tipoScatter) {
        struct Opcao { const char* id; const char* nome; };
        const Opcao arvores[] = {{"arvore", "Arvore"}, {"pinheiro", "Pinheiro"}};
        const Opcao pedras[] = {{"pedra", "Pedra"}, {"cristal", "Cristal"}};
        empurrarDesfazer();
        rngEstado = 987654321u + (uint32_t)(geradorSeed * 7919 + mapa.objetos.size() * 104729);
        float T = mapa.terrenoTamanho / 2 - 4;
        int colocados = 0, tentativas = 0;
        std::vector<Vec2> posicoes;
        while (colocados < scatterQtd && tentativas < scatterQtd * 14) {
            tentativas++;
            float ang = rng01() * 6.2831853f;
            float dist = std::sqrt(rng01()) * scatterRaio;
            float x = clampf(camAlvo.x + std::cos(ang) * dist, -T, T);
            float z = clampf(camAlvo.z + std::sin(ang) * dist, -T, T);
            float h = terreno.alturaEm(x, z);
            if (h <= mapa.ambiente.nivelAgua + 0.35f) continue; // fora da agua
            float e = terreno.passo();
            float inclinacao = std::sqrt(
                std::pow(terreno.alturaEm(x + e, z) - terreno.alturaEm(x - e, z), 2) +
                std::pow(terreno.alturaEm(x, z + e) - terreno.alturaEm(x, z - e), 2)) / (2 * e);
            if (inclinacao > 0.85f) continue; // nao planta em encosta forte
            bool perto = false;
            for (auto& q : posicoes) {
                float dx = q.x - x, dy = q.y - z;
                if (dx * dx + dy * dy < 9.0f) { perto = true; break; }
            }
            if (perto) continue;
            Opcao op;
            if (tipoScatter == 0) op = arvores[rng01() < 0.65f ? 0 : 1];
            else if (tipoScatter == 1) op = {"pinheiro", "Pinheiro"};
            else if (tipoScatter == 2) op = pedras[rng01() < 0.85f ? 0 : 1];
            else op = (rng01() < 0.7f) ? arvores[rng01() < 0.6f ? 0 : 1]
                                       : pedras[rng01() < 0.85f ? 0 : 1];
            MapObject o;
            o.id = mapa.proximoId++;
            o.tipo = op.id;
            o.nome = std::string("Espalhado ") + op.nome;
            o.pos = {x, 0, z};
            o.rot = {0, rng01() * 360.0f, 0};
            float esc = 0.7f + rng01() * 0.95f;
            o.escala = {esc, esc * (0.85f + rng01() * 0.4f), esc};
            mapa.objetos.push_back(o);
            posicoes.push_back({x, z});
            colocados++;
        }
        avisar(std::to_string(colocados) + " objetos espalhados");
        salvarAutosave();
    }
    int contarEspalhados() {
        int n = 0;
        for (auto& o : mapa.objetos) if (o.nome.rfind("Espalhado ", 0) == 0) n++;
        return n;
    }
    void limparEspalhados() {
        empurrarDesfazer();
        int antes = (int)mapa.objetos.size();
        mapa.objetos.erase(std::remove_if(mapa.objetos.begin(), mapa.objetos.end(),
            [](const MapObject& o){ return o.nome.rfind("Espalhado ", 0) == 0; }),
            mapa.objetos.end());
        if (selecionado() == nullptr) selId = -1;
        avisar(std::to_string(antes - (int)mapa.objetos.size()) + " espalhados removidos");
        salvarAutosave();
    }

    bool salvarArquivo(const std::string& caminho, const std::string& conteudo) {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(caminho).parent_path(), ec);
        std::ofstream f(caminho, std::ios::binary);
        if (!f) return false;
        f << conteudo;
        return true;
    }
    bool carregarArquivo(const std::string& caminho, bool avisarErro) {
        std::ifstream f(caminho, std::ios::binary);
        if (!f) { if (avisarErro) avisar("Arquivo nao encontrado"); return false; }
        std::string conteudo((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        MapData novo;
        if (!mapaDeJson(conteudo, novo)) { if (avisarErro) avisar("Mapa invalido"); return false; }
        mapa = std::move(novo);
        terreno.mapa = &mapa;
        terreno.alturasSujas = terreno.pinturaSuja = true;
        selId = -1;
        limparCaches();
        return true;
    }
    void salvarAutosave() {
        salvarArquivo(pastaArquivos + "/autosave.json", mapaParaJson(mapa));
    }
    void salvarMapa() {
        std::string caminho = pastaArquivos + "/mapas/" + mapa.nome + ".json";
        if (salvarArquivo(caminho, mapaParaJson(mapa))) avisar("Mapa salvo: " + mapa.nome);
        salvarAutosave();
    }
    void exportar(const std::string& tipo) {
        std::string caminho, conteudo;
        if (tipo == "json") {
            caminho = pastaArquivos + "/export/" + mapa.nome + ".mapforge.json";
            conteudo = mapaParaJson(mapa);
        } else if (tipo == "glb") {
            caminho = pastaArquivos + "/export/" + mapa.nome + ".glb";
            auto bytes = exportarGlb(mapa);
            conteudo.assign(bytes.begin(), bytes.end());
        } else if (tipo == "obj") {
            caminho = pastaArquivos + "/export/" + mapa.nome + ".obj";
            conteudo = exportarObj(mapa);
        } else if (tipo == "lua") {
            caminho = pastaArquivos + "/export/" + mapa.nome + ".lua";
            conteudo = exportarLua(mapa);
        } else if (tipo == "png") {
            int w = rend.largura, h = rend.altura;
            std::vector<uint8_t> px((size_t)w * h * 4);
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            // inverte vertical
            std::vector<uint8_t> inv(px.size());
            for (int j = 0; j < h; j++)
                memcpy(&inv[(size_t)j * w * 4], &px[(size_t)(h - 1 - j) * w * 4], (size_t)w * 4);
            auto png = codificarPng(inv.data(), w, h);
            caminho = pastaArquivos + "/export/" + mapa.nome + ".png";
            std::error_code ec;
            std::filesystem::create_directories(std::filesystem::path(caminho).parent_path(), ec);
            std::ofstream f(caminho, std::ios::binary);
            f.write((const char*)png.data(), png.size());
            if (plat.salvarDownloads) plat.salvarDownloads(caminho);
            avisar("Foto do mapa exportada (Downloads)");
            return;
        }
        if (salvarArquivo(caminho, conteudo)) {
            if (plat.salvarDownloads) plat.salvarDownloads(caminho);
            avisar("Exportado para Downloads: " + mapa.nome);
        } else avisar("Erro ao exportar");
    }

    // ---------------- interface ----------------
    // Widgets imediatos: desenham e registram área de toque.
    // Corta o texto com ".." para caber na largura dada (nunca vaza)
    std::string textoCaber(const std::string& texto, float larguraMax, float fonte) {
        if (rend.larguraTexto(texto, fonte) <= larguraMax) return texto;
        std::string t = texto;
        while (!t.empty() && rend.larguraTexto(t + "..", fonte) > larguraMax) t.pop_back();
        return t + "..";
    }
    bool botao(float x, float y, float w, float h, const std::string& rotulo,
               bool ativo = false, const std::string& icone = "") {
        Color fundo = ativo ? tema::fundoSelecionado() : tema::fundoBotao();
        rend.uiRetangulo(x, y + 2, w, h, {0, 0, 0, 0.25f}); // sombra simples
        rend.uiRetangulo(x, y, w, h, fundo);
        rend.uiBorda(x, y, w, h, tema::borda(), 1.0f);
        Color corTexto = tema::texto();
        if (ativo) rend.uiRetangulo(x, y, 4, h, tema::acento());
        float fonte = tema::tamanhoFonte();
        float tx = x + 12;
        bool temIcone = !icone.empty() && icones.count(icone);
        if (temIcone) {
            float si = std::min(h - 16, 30.0f);
            iconesUi.push_back({icones[icone], x + 9, y + (h - si) / 2, si, si, corTexto});
            tx = x + 15 + si;
        }
        std::string txt = textoCaber(rotulo, w - (tx - x) - 8, fonte);
        if (!temIcone) tx = x + std::max(6.0f, (w - rend.larguraTexto(txt, fonte)) / 2);
        rend.uiTexto(tx, y + (h - fonte) / 2, txt, fonte, corTexto);
        hits.push_back({x, y, w, h, nullptr, nullptr});
        return false; // ação registrada via botaoAcao
    }
    void botaoAcao(float x, float y, float w, float h, const std::string& rotulo,
                   std::function<void()> acao, bool ativo = false, const std::string& icone = "") {
        botao(x, y, w, h, rotulo, ativo, icone);
        hits.back().acao = std::move(acao);
    }
    void rotulo(float x, float y, const std::string& texto, Color cor = tema::textoFraco(),
                float fonte = 0) {
        rend.uiTexto(x, y, texto, fonte > 0 ? fonte : tema::tamanhoFontePequena(), cor);
    }
    void rotuloCaber(float x, float y, float larguraMax, const std::string& texto,
                     Color cor = tema::textoFraco(), float fonte = 0) {
        float f = fonte > 0 ? fonte : tema::tamanhoFontePequena();
        rend.uiTexto(x, y, textoCaber(texto, larguraMax, f), f, cor);
    }
    void secao(float x, float y, float w, const std::string& titulo) {
        rotuloCaber(x, y, w, titulo, tema::textoFraco(), tema::tamanhoFontePequena());
        rend.uiRetangulo(x, y + 17, w, 1, tema::borda());
    }
    // Slider horizontal: valor 0..1 via callback
    void slider(float x, float y, float w, float valor01, std::function<void(float)> aoMudar) {
        float h = 34;
        rend.uiRetangulo(x, y + h/2 - 4, w, 8, tema::fundoCampo());
        rend.uiRetangulo(x, y + h/2 - 4, w * clampf(valor01, 0, 1), 8, tema::acento());
        float cx = x + w * clampf(valor01, 0, 1);
        rend.uiCirculo(cx, y + h/2, 13, tema::texto());
        rend.uiCirculo(cx, y + h/2, 10.5f, tema::fundoBotaoHover());
        hits.push_back({x - 10, y - 4, w + 20, h + 8, nullptr,
            [x, w, aoMudar](float px) { aoMudar(clampf((px - x) / w, 0, 1)); }});
    }
    // Rotulo + slider com valor numerico a direita (linha completa de ajuste)
    void ajusteSlider(float x, float y, float w, const std::string& nome,
                      const std::string& valorTxt, float valor01,
                      std::function<void(float)> aoMudar) {
        rotuloCaber(x, y, w - 64, nome);
        float f = tema::tamanhoFonte();
        rend.uiTexto(x + w - rend.larguraTexto(valorTxt, f), y - 1, valorTxt, f, tema::texto());
        slider(x, y + 18, w, valor01, aoMudar);
    }
    // Campo numerico: rotulo (truncado) + [-] valor centralizado [+]
    void campoNumero(float x, float y, float w, const std::string& nome, float valor,
                     float passo, std::function<void(float)> aoMudar, const char* fmt = "%.1f") {
        float h = 38, bw = 40;
        float valorW = std::max(74.0f, w * 0.30f);
        float rotuloW = w - valorW - bw * 2 - 14;
        rotuloCaber(x, y + (h - tema::tamanhoFontePequena()) / 2, rotuloW, nome,
                    tema::textoFraco(), tema::tamanhoFonte());
        float bx = x + rotuloW + 6;
        botaoAcao(bx, y, bw, h, "-", [aoMudar, valor, passo]{ aoMudar(valor - passo); });
        float vx = bx + bw + 4;
        rend.uiRetangulo(vx, y, valorW, h, tema::fundoCampo());
        rend.uiBorda(vx, y, valorW, h, tema::borda(), 1.0f);
        char buf[32]; snprintf(buf, sizeof buf, fmt, valor);
        std::string txt = textoCaber(buf, valorW - 8, tema::tamanhoFonte());
        rend.uiTexto(vx + (valorW - rend.larguraTexto(txt, tema::tamanhoFonte())) / 2,
                     y + (h - tema::tamanhoFonte()) / 2, txt, tema::tamanhoFonte(), tema::texto());
        botaoAcao(vx + valorW + 4, y, bw, h, "+", [aoMudar, valor, passo]{ aoMudar(valor + passo); });
    }

    void desenharInterface(float /*dt*/) {
        hits.clear();
        iconesUi.clear();
        float W = rend.larguraUi(), H = rend.alturaUi();
        if (modoPlay) { desenharUiPlay(W, H); return; }
        desenharBarraTopo(W);
        desenharColunaModos(H);
        if (painelEsquerdo) desenharPainelEsquerdo(H);
        desenharBarraStatus(W, H);
        desenharCompasso(W);
        if (painelDireito) desenharPainelDireito(W, H);
        desenharAlcasPaineis(W, H);   // por cima dos paineis: prioridade no arrasto
        if (menuExportar) desenharMenuExportar(W, H);
        if (menuMapas) desenharMenuMapas(W, H);
        if (avisoTempo > 0 && !aviso.empty()) {
            float f = tema::tamanhoFonte();
            std::string txt = textoCaber(aviso, W - 120, f);
            float w = rend.larguraTexto(txt, f) + 36;
            float x = (W - w) / 2, y = H - 78;
            rend.uiRetangulo(x + 3, y + 3, w, 44, {0, 0, 0, 0.35f});
            rend.uiRetangulo(x, y, w, 44, tema::fundoPainel2());
            rend.uiBorda(x, y, w, 44, tema::borda(), 1.0f);
            rend.uiTexto(x + 18, y + (44 - f) / 2, txt, f, tema::texto());
        }
    }

    // Alcas de redimensionar (arrastar a borda) + abas para reabrir recolhidos
    void desenharAlcasPaineis(float W, float H) {
        float y0 = tema::alturaBarraTopo();
        float colW = tema::larguraColunaModos();
        auto alca = [&](float bx, std::function<void(float)> aoArrastar) {
            // faixa visivel com pegada (3 pontinhos) no meio
            rend.uiRetangulo(bx - 3, y0, 6, H - y0 - 30, tema::fundoPainel2());
            rend.uiRetangulo(bx - 1, y0, 2, H - y0 - 30, tema::acento());
            float cy = y0 + (H - y0 - 30) / 2;
            for (int i = -1; i <= 1; i++)
                rend.uiCirculo(bx, cy + i * 16, 3.2f, tema::texto());
            hits.push_back({bx - 15, y0, 30, H - y0 - 30, nullptr, std::move(aoArrastar)});
        };
        if (painelEsquerdo) {
            alca(colW + larguraEsq, [this, colW](float px) {
                larguraEsq = clampf(px - colW, tema::larguraPainelMin(), tema::larguraPainelMax());
            });
        } else {
            botaoAcao(colW + 2, y0 + 10, 34, 64, ">", [this]{ painelEsquerdo = true; });
        }
        if (painelDireito) {
            alca(W - larguraDir, [this, W](float px) {
                larguraDir = clampf(W - px, tema::larguraPainelMin(), tema::larguraPainelMax());
            });
        } else {
            botaoAcao(W - 36, y0 + 10, 34, 64, "<", [this]{ painelDireito = true; });
        }
    }

    void desenharBarraTopo(float W) {
        float h = tema::alturaBarraTopo();
        rend.uiRetangulo(0, 0, W, h, tema::fundoPainel());
        rend.uiRetangulo(0, h - 1, W, 1, tema::borda());
        botaoAcao(8, 5, 52, h - 10, "", [this]{ menuMapas = !menuMapas; menuExportar = false; },
                  menuMapas, "menu-2");
        rend.uiTexto(70, 7, "MAPFORGE", 17, tema::texto());
        rend.uiTexto(70, 30, textoCaber(mapa.nome, 150, tema::tamanhoFontePequena()),
                     tema::tamanhoFontePequena(), tema::textoFraco());
        float x = 232;
        botaoAcao(x, 5, 52, h - 10, "", [this]{ desfazer(); }, false, "arrow-back-up");
        x += 58;
        botaoAcao(x, 5, 52, h - 10, "", [this]{ refazer(); }, false, "arrow-forward-up");
        x += 58;
        botaoAcao(x, 5, 52, h - 10, "", [this]{ salvarMapa(); }, false, "device-floppy");
        // direita: Explorer, Play (primario), Exportar
        float bw = 132;
        float rx = W - bw - 10;
        botaoAcao(rx, 5, bw, h - 10, "Exportar", [this]{ menuExportar = !menuExportar; menuMapas = false; },
                  menuExportar, "file-export");
        rx -= bw + 8;
        rend.uiRetangulo(rx, 7, bw, h - 10, {0, 0, 0, 0.25f});
        rend.uiRetangulo(rx, 5, bw, h - 10, tema::primario());
        rend.uiBorda(rx, 5, bw, h - 10, tema::borda(), 1.0f);
        if (icones.count("player-play-filled"))
            iconesUi.push_back({icones["player-play-filled"], rx + 16, 13, 28, 28, tema::acentoTexto()});
        rend.uiTexto(rx + 54, 5 + (h - 10 - tema::tamanhoFonte()) / 2, "Play",
                     tema::tamanhoFonte(), tema::acentoTexto());
        hits.push_back({rx, 5, bw, h - 10, [this]{ entrarPlay(); }, nullptr});
        rx -= 60;
        botaoAcao(rx, 5, 52, h - 10, "", [this]{ painelDireito = !painelDireito; },
                  painelDireito, "list-tree");
    }

    // Coluna de modos a esquerda: Objetos/Terreno/Pintura/Ambiente/Mover
    void desenharColunaModos(float H) {
        float w = tema::larguraColunaModos(), y0 = tema::alturaBarraTopo();
        rend.uiRetangulo(0, y0, w, H - y0, tema::fundoPainel());
        rend.uiRetangulo(w - 1, y0, 1, H - y0, tema::borda());
        struct Modo { Ferramenta f; const char* nome; const char* icone; };
        const Modo modos[] = {
            {Ferramenta::Objetos, "Objetos", "cube"},
            {Ferramenta::Esculpir, "Terreno", "mountain"},
            {Ferramenta::Pintar, "Pintura", "brush"},
            {Ferramenta::Ambiente, "Ambiente", "sun"},
            {Ferramenta::Mover, "Mover", "arrows-move"},
        };
        float y = y0 + 10;
        for (auto& m : modos) {
            bool ativo = ferramenta == m.f;
            float itemH = 70;
            if (ativo) {
                rend.uiRetangulo(0, y, w, itemH, tema::fundoSelecionado());
                rend.uiRetangulo(0, y, 4, itemH, tema::acento());
            }
            if (icones.count(m.icone))
                iconesUi.push_back({icones[m.icone], (w - 30) / 2, y + 8, 30, 30,
                                    ativo ? tema::texto() : tema::textoFraco()});
            float fonte = 11.5f;
            while (fonte > 8 && rend.larguraTexto(m.nome, fonte) > w - 6) fonte -= 0.5f;
            float tw = rend.larguraTexto(m.nome, fonte);
            rend.uiTexto((w - tw) / 2, y + 46, m.nome, fonte,
                         ativo ? tema::texto() : tema::textoFraco());
            Ferramenta f = m.f;
            hits.push_back({0, y, w, itemH, [this, f]{ ferramenta = f; painelEsquerdo = true; }, nullptr});
            y += itemH + 6;
        }
    }

    void entrarPlay() {
        // nasce no spawn se existir
        for (auto& o : mapa.objetos)
            if (o.tipo == "spawn") { jogadorPos = {o.pos.x, baseObjeto(o) + 1.0f, o.pos.z}; jogadorYaw = o.rot.y; break; }
        jogadorVel = {0,0,0};
        modoPlay = true;
        avisar("Play: joystick para andar, arraste para olhar");
    }

    void painelBase(float x, float y, float w, float h, const std::string& titulo) {
        rend.uiRetangulo(x + 3, y + 3, w, h, {0, 0, 0, 0.30f}); // sombra
        rend.uiRetangulo(x, y, w, h, tema::fundoPainel());
        rend.uiBorda(x, y, w, h, tema::borda(), 1.0f);
        rend.uiRetangulo(x, y, w, 40, tema::fundoPainel2());
        rend.uiRetangulo(x, y + 39, w, 1, tema::borda());
        float f = tema::tamanhoFonteTitulo();
        rend.uiTexto(x + 14, y + (40 - f) / 2,
                     textoCaber(titulo, w - 66, f), f, tema::texto());
        // bloqueia toque atravessando o painel
        hits.push_back({x, y, w, h, []{}, nullptr});
    }
    // Botao de recolher no cabecalho do painel
    void botaoRecolher(float x, float y, const std::string& seta, std::function<void()> acao) {
        botaoAcao(x, y + 4, 38, 32, seta, std::move(acao));
    }

    // Controles comuns do pincel (tamanho/forca/suavidade/forma)
    float controlesPincel(float x, float y, float cw, bool comForma) {
        char buf[32];
        snprintf(buf, sizeof buf, "%.0f", pincelRaio);
        ajusteSlider(x, y, cw, "TAMANHO DO PINCEL", buf, (pincelRaio - 2) / 26.0f,
                     [this](float v){ pincelRaio = 2 + v * 26; });
        y += 58;
        snprintf(buf, sizeof buf, "%.0f%%", pincelForca * 100);
        ajusteSlider(x, y, cw, "FORCA", buf, (pincelForca - 0.08f) / 0.92f,
                     [this](float v){ pincelForca = 0.08f + v * 0.92f; });
        y += 58;
        snprintf(buf, sizeof buf, "%.0f%%", pincelSuavidade * 100);
        ajusteSlider(x, y, cw, "SUAVIDADE DA BORDA", buf, pincelSuavidade,
                     [this](float v){ pincelSuavidade = v; });
        y += 58;
        if (comForma) {
            botaoAcao(x, y, cw/2 - 4, 40, "Circulo", [this]{ pincelForma = 0; }, pincelForma == 0, "focus-2");
            botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 40, "Quadrado", [this]{ pincelForma = 1; }, pincelForma == 1, "box");
            y += 50;
        }
        return y;
    }

    void desenharPainelEsquerdo(float H) {
        float colW = tema::larguraColunaModos();
        float w = larguraEsq;
        float y0 = tema::alturaBarraTopo();
        float h = H - y0 - 30; // acima da barra de status
        std::string titulo;
        switch (ferramenta) {
            case Ferramenta::Mover: titulo = "Mover / Selecionar"; break;
            case Ferramenta::Pintar: titulo = "Pintar Materiais"; break;
            case Ferramenta::Esculpir: titulo = "Editor de Terreno"; break;
            case Ferramenta::Objetos: titulo = "Objetos e Assets"; break;
            case Ferramenta::Ambiente: titulo = "Ambiente e Ceu"; break;
        }
        painelBase(colW, y0, w, h, titulo);
        botaoRecolher(colW + w - 44, y0, "<<", [this]{ painelEsquerdo = false; });
        float x = colW + 14, y = y0 + 54, cw = w - 28;
        float fimY = y0 + h - 12;
        if (ferramenta == Ferramenta::Mover) {
            rotuloCaber(x, y, cw, "Arraste um objeto para mover."); y += 24;
            rotuloCaber(x, y, cw, "Arraste o fundo para girar a camera."); y += 24;
            rotuloCaber(x, y, cw, "Pinca com dois dedos para zoom."); y += 38;
            if (auto* o = selecionado()) {
                secao(x, y, cw, "OBJETO SELECIONADO"); y += 30;
                rend.uiTexto(x, y, textoCaber(o->nome, cw, tema::tamanhoFonteTitulo()),
                             tema::tamanhoFonteTitulo(), tema::texto()); y += 36;
                botaoAcao(x, y, cw/2 - 4, 42, "Girar -15", [this]{ empurrarDesfazer(); if (auto* s2 = selecionado()) s2->rot.y -= 15; }, false, "rotate-3d");
                botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, "Girar +15", [this]{ empurrarDesfazer(); if (auto* s2 = selecionado()) s2->rot.y += 15; }, false, "rotate-3d");
                y += 54;
                secao(x, y, cw, "ESCALA RAPIDA"); y += 30;
                const float escalas[] = {0.5f, 1.0f, 2.0f, 4.0f};
                for (int i = 0; i < 4; i++) {
                    char buf[16]; snprintf(buf, sizeof buf, "%.1fx", escalas[i]);
                    float bw = (cw - 18) / 4;
                    botaoAcao(x + i * (bw + 6), y, bw, 40, buf,
                              [this, e = escalas[i]]{ empurrarDesfazer(); if (auto* s2 = selecionado()) s2->escala = {e, e, e}; });
                }
                y += 54;
                botaoAcao(x, y, cw/2 - 4, 42, "Duplicar", [this]{ duplicarSelecionado(); }, false, "copy");
                botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, "Apagar", [this]{ apagarSelecionado(); }, false, "trash");
                y += 58;
            } else {
                rotuloCaber(x, y, cw, "Nenhum objeto selecionado."); y += 26;
                rotuloCaber(x, y, cw, "Toque num objeto do mapa ou da lista"); y += 22;
                rotuloCaber(x, y, cw, "Explorer a direita."); y += 40;
            }
            botaoAcao(x, y, cw/2 - 4, 42, "Desfazer", [this]{ desfazer(); }, false, "arrow-back-up");
            botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, snapGrade ? "Grade: 1m" : "Grade: livre",
                      [this]{ snapGrade = !snapGrade; }, snapGrade, "grid-dots");
        } else if (ferramenta == Ferramenta::Pintar) {
            botaoAcao(x, y, cw/2 - 4, 42, "Material", [this]{ modoCaminho = false; }, !modoCaminho, "brush");
            botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, "Caminho", [this]{
                modoCaminho = true;
                if (materialSel == indiceMaterial("grama")) materialSel = indiceMaterial("terra");
            }, modoCaminho, "road");
            y += 50;
            rotuloCaber(x, y, cw, modoCaminho
                ? "Arraste: pinta e nivela o terreno (estrada)."
                : "Selecione o material e pinte arrastando.");
            y += 28;
            float gradeH = std::max(110.0f, fimY - y - 58 * 3 - 50 - 54);
            y = gradeMateriais(x, y, cw, gradeH, rolagemMateriais,
                [this](int idx){ materialSel = idx; }, materialSel);
            y += 10;
            y = controlesPincel(x, y, cw, true);
            botaoAcao(x, y, cw/2 - 4, 42, "Preencher tudo", [this]{
                empurrarDesfazer();
                terreno.preencherMaterial(materialSel);
                mapa.chaoTextura.clear();
            }, false, "paint");
            botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, "Desfazer", [this]{ desfazer(); }, false, "arrow-back-up");
        } else if (ferramenta == Ferramenta::Esculpir) {
            botaoAcao(x, y, cw/2 - 4, 40, "Esculpir", [this]{ abaTerreno = 0; }, abaTerreno == 0, "mountain");
            botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 40, "Gerar", [this]{ abaTerreno = 1; }, abaTerreno == 1, "world");
            y += 50;
            if (abaTerreno == 0) {
                secao(x, y, cw, "ESCULPIR"); y += 30;
                const char* modos[] = {"Levantar", "Abaixar", "Suavizar", "Achatar", "Plato", "Ruido"};
                const char* iconesModo[] = {"arrow-up", "arrow-down", "droplet", "eraser", "stairs", "texture"};
                for (int i = 0; i < 6; i++) {
                    float bw = (cw - 12) / 3;
                    botaoAcao(x + (i % 3) * (bw + 6), y + (i / 3) * 50, bw, 42, modos[i],
                              [this, i]{ modoEsculpir = i; }, modoEsculpir == i, iconesModo[i]);
                }
                y += 104;
                rotuloCaber(x, y, cw, "Arraste sobre o terreno para esculpir."); y += 28;
                y = controlesPincel(x, y, cw, true);
                campoNumero(x, y, cw, "Nivel da agua", mapa.ambiente.nivelAgua, 0.4f,
                            [this](float v){ mapa.ambiente.nivelAgua = clampf(v, -6, 20); });
                y += 50;
                botaoAcao(x, y, cw, 42, "Desfazer", [this]{ desfazer(); }, false, "arrow-back-up");
            } else {
                secao(x, y, cw, "GERADOR DE TERRENO"); y += 30;
                const char* presets[] = {"Ilha", "Montanhas", "Vale", "Planicie"};
                const char* presetIcones[] = {"world", "mountain", "droplet", "seedling"};
                for (int i = 0; i < 4; i++) {
                    botaoAcao(x + (i % 2) * (cw/2 + 4), y + (i / 2) * 50, cw/2 - 4, 42,
                              presets[i], [this, i]{ gerarTerrenoPreset(i); }, false, presetIcones[i]);
                }
                y += 104;
                char seedBuf[64];
                snprintf(seedBuf, sizeof seedBuf, "Seed atual: %d (muda a cada geracao)", geradorSeed);
                rotuloCaber(x, y, cw, seedBuf); y += 30;
                secao(x, y, cw, "FERRAMENTAS DO TERRENO"); y += 30;
                botaoAcao(x, y, cw/2 - 4, 42, "Erodir", [this]{
                    empurrarDesfazer(); terreno.erodir(60, 32.0f, 0.6f); avisar("Erosao aplicada: encostas naturais");
                }, false, "mountain-filled");
                botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, "Suavizar tudo", [this]{
                    empurrarDesfazer(); terreno.suavizarTudo(2, 0.7f); avisar("Terreno suavizado");
                }, false, "droplet");
                y += 54;
                char resBuf[64];
                snprintf(resBuf, sizeof resBuf, "RESOLUCAO DO TERRENO (%d)", mapa.terrenoN);
                secao(x, y, cw, resBuf); y += 30;
                const int resolucoes[] = {65, 129, 193};
                const char* resNomes[] = {"65 Normal", "129 Alta", "193 Ultra"};
                for (int i = 0; i < 3; i++) {
                    float bw = (cw - 12) / 3;
                    int n = resolucoes[i];
                    botaoAcao(x + i * (bw + 6), y, bw, 42, resNomes[i], [this, n]{ definirResolucao(n); },
                              mapa.terrenoN == n);
                }
                y += 54;
                botaoAcao(x, y, cw/2 - 4, 42, "Desfazer", [this]{ desfazer(); }, false, "arrow-back-up");
                botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, "Zerar terreno", [this]{
                    empurrarDesfazer();
                    std::fill(mapa.alturas.begin(), mapa.alturas.end(), 0.0f);
                    terreno.alturasSujas = true;
                }, false, "eraser");
            }
        } else if (ferramenta == Ferramenta::Objetos) {
            secao(x, y, cw, "ESPALHAR NA NATUREZA"); y += 30;
            const char* scatterNomes[] = {"Arvores", "Pinheiros", "Pedras", "Misto"};
            for (int i = 0; i < 4; i++) {
                botaoAcao(x + (i % 2) * (cw/2 + 4), y + (i / 2) * 50, cw/2 - 4, 42,
                          scatterNomes[i], [this, i]{ espalharObjetos(i); }, false, "tree");
            }
            y += 104;
            char buf[32];
            snprintf(buf, sizeof buf, "%d", scatterQtd);
            ajusteSlider(x, y, cw, "QUANTIDADE", buf, (scatterQtd - 5) / 145.0f,
                         [this](float v){ scatterQtd = 5 + (int)(v * 145); });
            y += 58;
            snprintf(buf, sizeof buf, "%.0f", scatterRaio);
            ajusteSlider(x, y, cw, "RAIO AO REDOR DA CAMERA", buf, (scatterRaio - 10) / 54.0f,
                         [this](float v){ scatterRaio = 10 + v * 54; });
            y += 58;
            int nEsp = contarEspalhados();
            botaoAcao(x, y, cw, 40,
                      nEsp > 0 ? ("Limpar espalhados (" + std::to_string(nEsp) + ")")
                               : std::string("Limpar espalhados"),
                      [this]{ limparEspalhados(); }, false, "trash");
            y += 52;
            secao(x, y, cw, "BIBLIOTECA (TOQUE PARA ADICIONAR)"); y += 30;
            float alturaGrade = std::max(80.0f, fimY - y - 100);
            y = gradeObjetos(x, y, cw, alturaGrade);
            y += 10;
            botaoAcao(x, y, cw/2 - 4, 42, "Asset 3D", [this]{
                if (plat.abrirSeletor) plat.abrirSeletor("asset");
            }, false, "file-import");
            botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 42, "Textura", [this]{
                if (plat.abrirSeletor) plat.abrirSeletor("textura");
            }, false, "photo");
        } else if (ferramenta == Ferramenta::Ambiente) {
            char buf[64];
            int hh = (int)mapa.ambiente.hora, mm = (int)((mapa.ambiente.hora - hh) * 60);
            snprintf(buf, sizeof buf, "%02d:%02d", hh, mm);
            ajusteSlider(x, y, cw, "HORA DO DIA", buf, mapa.ambiente.hora / 24.0f,
                         [this](float v){ mapa.ambiente.hora = v * 24.0f; });
            y += 66;
            secao(x, y, cw, "CLIMA / PRESETS"); y += 30;
            struct Preset { const char* id; const char* nome; float hora; };
            const Preset presets[] = {
                {"dia", "Dia ensolarado", 10.5f}, {"por_do_sol", "Por do sol", 17.8f},
                {"noite", "Noite", 22.5f}, {"chuva", "Chuva", 15.0f},
                {"neve", "Neve", 11.0f}, {"vulcao", "Vulcao", 19.5f},
            };
            for (auto& pr : presets) {
                botaoAcao(x, y, cw, 42, pr.nome, [this, pr]{
                    mapa.ambiente.clima = pr.id; mapa.ambiente.hora = pr.hora;
                }, mapa.ambiente.clima == pr.id, "cloud");
                y += 50;
            }
            y += 8;
            snprintf(buf, sizeof buf, "%.0f%%", mapa.ambiente.nevoa * 100);
            ajusteSlider(x, y, cw, "NEVOA", buf, mapa.ambiente.nevoa,
                         [this](float v){ mapa.ambiente.nevoa = v; });
            y += 58;
            snprintf(buf, sizeof buf, "%.2f", mapa.ambiente.brilho);
            ajusteSlider(x, y, cw, "BRILHO", buf, (mapa.ambiente.brilho - 0.4f) / 1.4f,
                         [this](float v){ mapa.ambiente.brilho = 0.4f + v * 1.4f; });
            y += 66;
            botaoAcao(x, y, cw, 42,
                      !rend.sombraOk ? "Sombras: indisponivel" : (mapa.ambiente.sombras ? "Sombras: ligadas" : "Sombras: desligadas"),
                      [this]{ if (rend.sombraOk) mapa.ambiente.sombras = !mapa.ambiente.sombras; },
                      rend.sombraOk && mapa.ambiente.sombras, "sun");
        }
    }

    // Grade de materiais com miniatura de cor + nome; retorna novo y
    float gradeMateriais(float x, float y, float w, float alturaDisp, float& rolagem,
                         std::function<void(int)> aoEscolher, int selecionadoIdx) {
        const auto& mats = materiais();
        int colunas = std::max(2, std::min(5, (int)(w / 92)));
        float celW = (w - (colunas - 1) * 6) / colunas;
        float celH = 66;
        int linhas = ((int)mats.size() + colunas - 1) / colunas;
        float conteudoH = linhas * (celH + 6);
        rolagem = clampf(rolagem, 0, std::max(0.0f, conteudoH - alturaDisp));
        // área de rolagem por arrasto
        hits.push_back({x, y, w, alturaDisp, nullptr,
            [this, &rolagem](float){ /* rolagem tratada no toque vertical */ }});
        for (int i = 0; i < (int)mats.size(); i++) {
            float cx = x + (i % colunas) * (celW + 6);
            float cy = y + (i / colunas) * (celH + 6) - rolagem;
            if (cy + celH < y || cy > y + alturaDisp) continue;
            Color c = mats[i].cor;
            rend.uiRetangulo(cx, cy, celW, 34, c);
            rend.uiRetangulo(cx, cy + 20, celW, 14, mats[i].cor2);
            if (i == selecionadoIdx) rend.uiBorda(cx - 2, cy - 2, celW + 4, celH + 4, tema::acento(), 2.5f);
            else rend.uiBorda(cx, cy, celW, celH, tema::borda(), 1.0f);
            rend.uiRetangulo(cx, cy + 34, celW, celH - 34, tema::fundoBotao());
            float nf = 11.5f;
            std::string nome = textoCaber(mats[i].nome, celW - 8, nf);
            rend.uiTexto(cx + (celW - rend.larguraTexto(nome, nf)) / 2, cy + 43, nome, nf, tema::texto());
            hits.push_back({cx, cy, celW, celH, [aoEscolher, i]{ aoEscolher(i); }, nullptr});
        }
        return y + alturaDisp;
    }

    float gradeObjetos(float x, float y, float w, float alturaDisp) {
        struct Item { std::string rotulo; std::function<void()> acao; };
        std::vector<Item> itens;
        for (auto& def : bibliotecaObjetos()) {
            std::string id = def.id, nome = def.nome;
            itens.push_back({nome, [this, id, nome]{ adicionarObjeto(id, nome); }});
        }
        for (size_t i = 0; i < mapa.assets.size(); i++) {
            std::string nome = mapa.assets[i].nome;
            itens.push_back({"Asset: " + nome, [this, i, nome]{ adicionarObjeto("asset", nome, (int)i); }});
        }
        int colunas = std::max(2, std::min(4, (int)(w / 128)));
        float celW = (w - (colunas - 1) * 6) / colunas, celH = 46;
        int linhas = ((int)itens.size() + colunas - 1) / colunas;
        float conteudoH = linhas * (celH + 6);
        rolagemObjetos = clampf(rolagemObjetos, 0, std::max(0.0f, conteudoH - alturaDisp));
        for (size_t i = 0; i < itens.size(); i++) {
            float cx = x + (i % colunas) * (celW + 6);
            float cy = y + (i / colunas) * (celH + 6) - rolagemObjetos;
            if (cy + celH < y || cy > y + alturaDisp) continue;
            botaoAcao(cx, cy, celW, celH, itens[i].rotulo, itens[i].acao, false, "cube");
        }
        return y + alturaDisp;
    }

    void desenharPainelDireito(float W, float H) {
        float w = larguraDir;
        float x0 = W - w;
        float y0 = tema::alturaBarraTopo();
        painelBase(x0, y0, w, H - y0 - 30, "Explorer");
        botaoRecolher(x0 + w - 44, y0, ">>", [this]{ painelDireito = false; });
        float x = x0 + 14, y = y0 + 54, cw = w - 28;
        // lista de objetos
        float listaH = std::min(230.0f, (H - y0) * 0.36f);
        rend.uiRetangulo(x, y, cw, listaH, tema::fundoCampo());
        rend.uiBorda(x, y, cw, listaH, tema::borda(), 1.0f);
        float itemH = tema::alturaItemLista();
        float conteudoH = mapa.objetos.size() * itemH;
        rolagemExplorer = clampf(rolagemExplorer, 0, std::max(0.0f, conteudoH - listaH));
        for (size_t i = 0; i < mapa.objetos.size(); i++) {
            float iy = y + i * itemH - rolagemExplorer;
            if (iy + itemH < y || iy > y + listaH) continue;
            auto& o = mapa.objetos[i];
            if (o.id == selId) {
                rend.uiRetangulo(x + 1, iy, cw - 2, itemH, tema::fundoSelecionado());
                rend.uiRetangulo(x + 1, iy, 3, itemH, tema::selecao3d());
            }
            rend.uiTexto(x + 12, iy + (itemH - tema::tamanhoFonte()) / 2,
                         textoCaber(o.nome, cw - 24, tema::tamanhoFonte()),
                         tema::tamanhoFonte(), tema::texto());
            int id = o.id;
            hits.push_back({x, iy, cw, itemH, [this, id]{ selId = id; }, nullptr});
        }
        y += listaH + 16;
        secao(x, y, cw, "PROPRIEDADES"); y += 30;
        auto* o = selecionado();
        if (!o) {
            rotulo(x, y, "Selecione um objeto."); y += 22;
            rotulo(x, y, "Textura do chao inteiro:"); y += 24;
            botaoAcao(x, y, cw, 36, mapa.chaoTextura.empty() ? "Chao: pintura" : "Chao: textura",
                      [this]{ mapa.chaoTextura.clear(); });
            y += 44;
            float gy = gradeMateriais(x, y, cw, std::max(80.0f, H - y - 16), rolagemMateriais,
                [this](int idx){ mapa.chaoTextura = materiais()[idx].id; },
                mapa.chaoTextura.empty() ? -1 : indiceMaterial(mapa.chaoTextura));
            (void)gy;
            return;
        }
        // nome (toque abre diálogo de texto da plataforma)
        rend.uiRetangulo(x, y, cw, 40, tema::fundoCampo());
        rend.uiBorda(x, y, cw, 40, tema::borda(), 1.0f);
        rend.uiTexto(x + 12, y + (40 - tema::tamanhoFonte()) / 2,
                     textoCaber(o->nome, cw - 24, tema::tamanhoFonte()),
                     tema::tamanhoFonte(), tema::texto());
        hits.push_back({x, y, cw, 40, [this]{
            if (plat.pedirTexto && selecionado())
                plat.pedirTexto(2, "Nome do objeto", selecionado()->nome);
        }, nullptr});
        y += 52;
        campoNumero(x, y, cw, "Pos X", o->pos.x, 1.0f, [this](float v){ if (auto* s = selecionado()) s->pos.x = v; }); y += 46;
        campoNumero(x, y, cw, "Pos Z", o->pos.z, 1.0f, [this](float v){ if (auto* s = selecionado()) s->pos.z = v; }); y += 46;
        campoNumero(x, y, cw, "Altura", o->pos.y, 0.5f, [this](float v){ if (auto* s = selecionado()) s->pos.y = v; }); y += 46;
        campoNumero(x, y, cw, "Rotacao Y", o->rot.y, 15.0f, [this](float v){ if (auto* s = selecionado()) s->rot.y = v; }, "%.0f"); y += 40;
        campoNumero(x, y, cw, "Escala X", o->escala.x, 0.25f, [this](float v){ if (auto* s = selecionado()) s->escala.x = clampf(v, 0.1f, 20); }, "%.2f"); y += 40;
        campoNumero(x, y, cw, "Escala Y", o->escala.y, 0.25f, [this](float v){ if (auto* s = selecionado()) s->escala.y = clampf(v, 0.1f, 20); }, "%.2f"); y += 40;
        campoNumero(x, y, cw, "Escala Z", o->escala.z, 0.25f, [this](float v){ if (auto* s = selecionado()) s->escala.z = clampf(v, 0.1f, 20); }, "%.2f"); y += 46;
        // cor
        rotulo(x, y, "COR"); y += 20;
        const Color cores[] = {{1,1,1,1},{0.85f,0.25f,0.22f,1},{0.95f,0.6f,0.15f,1},{0.95f,0.85f,0.25f,1},
                               {0.3f,0.75f,0.35f,1},{0.2f,0.55f,0.95f,1},{0.55f,0.35f,0.9f,1},{0.2f,0.2f,0.22f,1}};
        for (int i = 0; i < 8; i++) {
            float cx = x + i * (cw / 8);
            rend.uiRetangulo(cx + 2, y, cw / 8 - 4, 28, cores[i]);
            rend.uiBorda(cx + 2, y, cw / 8 - 4, 28, tema::borda(), 1.0f);
            Color c = cores[i];
            hits.push_back({cx, y, cw / 8, 28, [this, c]{
                if (auto* s = selecionado()) { s->cor = c; s->usarCor = true; }
            }, nullptr});
        }
        y += 40;
        botaoAcao(x, y, cw/2 - 4, 34, o->apoiar ? "Apoiar: sim" : "Apoiar: nao",
                  [this]{ if (auto* s = selecionado()) s->apoiar = !s->apoiar; }, o->apoiar);
        botaoAcao(x + cw/2 + 4, y, cw/2 - 4, 34, "Sem textura",
                  [this]{ if (auto* s = selecionado()) s->textura.clear(); });
        y += 44;
        rotulo(x, y, "TEXTURA DO OBJETO"); y += 20;
        float alturaDisp = std::max(70.0f, H - y - 14);
        gradeMateriais(x, y, cw, alturaDisp, rolagemMateriais,
            [this](int idx){ if (auto* s = selecionado()) s->textura = materiais()[idx].id; },
            o->textura.empty() || o->textura.rfind("img:", 0) == 0 ? -1 : indiceMaterial(o->textura));
    }

    void desenharMenuExportar(float W, float H) {
        float w = std::min(520.0f, W - 60), h = std::min(560.0f, H - 40);
        float x = (W - w) / 2, y = (H - h) / 2;
        painelBase(x, y, w, h, "Exportar mapa");
        float cx = x + 18, cy = y + 50, cw = w - 36;
        rotuloCaber(cx, cy, cw, "Pacote .json: reabre no MAPFORGE (tudo incluso)."); cy += 22;
        botaoAcao(cx, cy, cw, 40, "Exportar pacote completo", [this]{ exportar("json"); menuExportar = false; }, false, "package");
        cy += 50;
        rotuloCaber(cx, cy, cw, "Roblox Studio/Rustudio: Terrain real + modelos."); cy += 22;
        botaoAcao(cx, cy, cw, 40, "Exportar script Lua", [this]{ exportar("lua"); menuExportar = false; }, false, "file-export");
        cy += 50;
        rotuloCaber(cx, cy, cw, "GLB: Blender, Unity, Godot, Roblox (com cores)."); cy += 22;
        botaoAcao(cx, cy, cw, 40, "Exportar modelo 3D (.glb)", [this]{ exportar("glb"); menuExportar = false; }, false, "cube");
        cy += 50;
        rotuloCaber(cx, cy, cw, "OBJ: cena inteira com cor por vertice."); cy += 22;
        botaoAcao(cx, cy, cw, 40, "Exportar modelo 3D (.obj)", [this]{ exportar("obj"); menuExportar = false; }, false, "cube");
        cy += 50;
        botaoAcao(cx, cy, cw, 40, "Foto do mapa (PNG)", [this]{ exportar("png"); menuExportar = false; }, false, "camera");
        cy += 50;
        botaoAcao(cx, cy, cw, 38, "Fechar", [this]{ menuExportar = false; });
    }

    void desenharMenuMapas(float W, float H) {
        float w = std::min(500.0f, W - 60), h = std::min(440.0f, H - 60);
        float x = (W - w) / 2, y = (H - h) / 2;
        painelBase(x, y, w, h, "Meus mapas");
        float cx = x + 18, cy = y + 52, cw = w - 36;
        botaoAcao(cx, cy, cw/2 - 4, 40, "Novo mapa", [this]{
            mapaLimpo(); limparCaches(); menuMapas = false;
        }, false, "plus");
        botaoAcao(cx + cw/2 + 4, cy, cw/2 - 4, 40, "Renomear", [this]{
            if (plat.pedirTexto) plat.pedirTexto(1, "Nome do mapa", mapa.nome);
        }, false, "pencil");
        cy += 50;
        botaoAcao(cx, cy, cw, 40, "Importar pacote .json", [this]{
            if (plat.abrirSeletor) plat.abrirSeletor("mapa");
            menuMapas = false;
        }, false, "file-import");
        cy += 50;
        botaoAcao(cx, cy, cw, 40, "Abrir exemplo", [this]{
            abrirExemplo(); menuMapas = false;
        }, false, "world");
        cy += 52;
        rotulo(cx, cy, "SALVOS NO APARELHO"); cy += 24;
        std::error_code ec;
        std::string pasta = pastaArquivos + "/mapas";
        int mostrados = 0;
        if (std::filesystem::exists(pasta, ec)) {
            for (auto& entrada : std::filesystem::directory_iterator(pasta, ec)) {
                if (mostrados >= 5) break;
                std::string caminho = entrada.path().string();
                std::string nome = entrada.path().stem().string();
                botaoAcao(cx, cy, cw, 38, nome, [this, caminho]{
                    if (carregarArquivo(caminho, true)) avisar("Mapa aberto");
                    menuMapas = false;
                }, false, "world");
                cy += 44; mostrados++;
            }
        }
        if (mostrados == 0) { rotulo(cx, cy, "Nenhum mapa salvo ainda."); cy += 24; }
        botaoAcao(cx, y + h - 52, cw, 38, "Fechar", [this]{ menuMapas = false; });
    }

    void desenharBarraStatus(float W, float H) {
        float h = 30, y = H - h;
        rend.uiRetangulo(0, y, W, h, tema::fundoPainel());
        rend.uiRetangulo(0, y, W, 1, tema::borda());
        std::string txt = mapa.nome + "  -  " + std::to_string(mapa.objetos.size()) + " objetos";
        if (auto* o = selecionado()) txt += "  -  selecionado: " + o->nome;
        txt += "  -  autosave ativo  -  arraste a borda das abas para redimensionar";
        float f = tema::tamanhoFontePequena();
        rend.uiTexto(14, y + (h - f) / 2, textoCaber(txt, W - 28, f), f, tema::textoFraco());
    }

    void desenharCompasso(float W) {
        float cx = W - (painelDireito ? larguraDir + 52 : 52);
        float cy = tema::alturaBarraTopo() + 44;
        rend.uiCirculo(cx, cy, 30, {0,0,0,0.28f});
        float yaw = deg2rad(camYaw);
        // projeta eixos do mundo na tela (aprox. ortografica)
        auto eixo = [&](Vec3 dir, Color cor, const char* rot) {
            Vec3 frente = (alvoCamera() - posCamera()).normalized();
            Vec3 direita = cross(frente, {0,1,0}).normalized();
            Vec3 cima = cross(direita, frente);
            float sx = dot(dir, direita), sy = dot(dir, cima);
            float ex = cx + sx * 24, ey = cy - sy * 24;
            rend.uiCirculo(ex, ey, 8, cor);
            rend.uiTexto(ex - 4, ey - 6, rot, 12, tema::texto());
        };
        eixo({1,0,0}, tema::eixoX(), "X");
        eixo({0,1,0}, tema::eixoY(), "Y");
        eixo({0,0,1}, tema::eixoZ(), "Z");
        (void)yaw;
    }

    void desenharUiPlay(float W, float H) {
        botaoAcao(16, 14, 150, 52, "Parar", [this]{ modoPlay = false; }, false, "player-stop");
        // joystick
        float jx = 120, jy = H - 130, jr = 68;
        rend.uiCirculo(jx, jy, jr, {1,1,1,0.14f});
        rend.uiCirculo(jx + joystick.x * 34, jy + joystick.y * 34, 30, {1,1,1,0.30f});
        hits.push_back({jx - jr, jy - jr, jr * 2, jr * 2, nullptr,
            [this, jx, jy](float){ (void)jx; (void)jy; }});
        // botão pular
        rend.uiCirculo(W - 110, H - 120, 50, {1,1,1,0.20f});
        rend.uiTexto(W - 110 - rend.larguraTexto("PULAR", 15) / 2, H - 128, "PULAR", 15, tema::texto());
        hits.push_back({W - 160, H - 170, 100, 100, [this]{ puloPedido = true; }, nullptr});
        if (avisoTempo > 0 && !aviso.empty()) {
            float f = tema::tamanhoFonte();
            std::string txt = textoCaber(aviso, W - 120, f);
            float w = rend.larguraTexto(txt, f) + 36;
            rend.uiRetangulo((W - w) / 2, 14, w, 44, tema::fundoPainel2());
            rend.uiTexto((W - w) / 2 + 18, 14 + (44 - f) / 2, txt, f, tema::texto());
        }
    }

    void desenharIconesUi() {
        if (iconesUi.empty()) return;
        // desenha ícones texturizados por cima da UI (shader de malha 2D via UI batch próprio)
        // Reusa o programa de UI com textura através de quads coloridos não é possível;
        // então desenhamos com o programa de malha em espaço de tela usando triângulos.
        // Implementação simples: um quad por ícone com o shader de UI texturizado.
        // (O programa é criado sob demanda.)
        static GLuint prog = 0;
        if (!prog) {
            prog = criarPrograma(
                "#version 300 es\nlayout(location=0) in vec2 aPos; layout(location=1) in vec2 aUv;\n"
                "out vec2 vUv; void main(){ vUv=aUv; gl_Position=vec4(aPos,0.0,1.0); }",
                "#version 300 es\nprecision mediump float; in vec2 vUv;\n"
                "uniform sampler2D uTex; uniform vec4 uCor; out vec4 frag;\n"
                "void main(){ vec4 t=texture(uTex,vUv); frag=vec4(uCor.rgb, t.a*uCor.a); }");
        }
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(prog);
        for (auto& ic : iconesUi) {
            float esc = rend.uiEscala;
            float x0 = ic.x * esc / rend.largura * 2 - 1, x1 = (ic.x + ic.w) * esc / rend.largura * 2 - 1;
            float y0 = 1 - ic.y * esc / rend.altura * 2, y1 = 1 - (ic.y + ic.h) * esc / rend.altura * 2;
            float verts[] = {x0,y0,0,0, x1,y0,1,0, x1,y1,1,1, x0,y0,0,0, x1,y1,1,1, x0,y1,0,1};
            GLuint vao, vbo;
            glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glBufferData(GL_ARRAY_BUFFER, sizeof verts, verts, GL_STREAM_DRAW);
            glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, nullptr);
            glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (void*)8);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, ic.tex);
            glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
            glUniform4f(glGetUniformLocation(prog, "uCor"), ic.cor.r, ic.cor.g, ic.cor.b, ic.cor.a);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glBindVertexArray(0);
            glDeleteBuffers(1, &vbo); glDeleteVertexArrays(1, &vao);
        }
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        iconesUi.clear();
    }

    void duplicarSelecionado() {
        auto* o = selecionado(); if (!o) return;
        empurrarDesfazer(); o = selecionado();
        MapObject copia = *o;
        copia.id = mapa.proximoId++;
        copia.nome = o->nome + " copia";
        copia.pos.x += 4; copia.pos.z += 4;
        mapa.objetos.push_back(copia);
        selId = copia.id;
    }
    void apagarSelecionado() {
        empurrarDesfazer();
        mapa.objetos.erase(std::remove_if(mapa.objetos.begin(), mapa.objetos.end(),
            [this](const MapObject& o){ return o.id == selId; }), mapa.objetos.end());
        selId = -1;
    }

public:
    // ---------------- toque ----------------
    // acao: 0 desceu, 1 moveu, 2 subiu, 3 cancelou
    void toque(int acao, int id, float xFis, float yFis) {
        // toque chega em pixels fisicos; toda a UI/cena usa unidades logicas
        float x = xFis / rend.uiEscala, y = yFis / rend.uiEscala;
        if (acao == 0) {
            Toque t; t.id = id; t.x = t.xIni = x; t.y = t.yIni = y;
            // UI primeiro (último hit desenhado tem prioridade)
            for (int i = (int)hits.size() - 1; i >= 0; i--) {
                auto& h = hits[i];
                if (x >= h.x && x <= h.x + h.w && y >= h.y && y <= h.y + h.h) {
                    t.naUi = true;
                    if (h.arrastar) { sliderAtivo = h.arrastar; h.arrastar(x); }
                    else if (h.acao) h.acao();
                    break;
                }
            }
            toques.push_back(t);
            if (!t.naUi && toques.size() == 1) comecarArrastoCena(x, y);
            if (toques.size() == 2) {
                pincaDist = distanciaToques();
                pintando = false; arrastandoObjeto = -1;
            }
        } else if (acao == 1) {
            Toque* t = nullptr;
            for (auto& tt : toques) if (tt.id == id) t = &tt;
            if (!t) return;
            float dx = x - t->x, dy = y - t->y;
            t->x = x; t->y = y;
            if (sliderAtivo && t->naUi) { sliderAtivo(x); return; }
            if (t->naUi) {
                // rolagem vertical de listas/painéis (larguras atuais das abas)
                float colW = tema::larguraColunaModos();
                if (painelEsquerdo && x >= colW && x < colW + larguraEsq) {
                    rolagemMateriais = std::max(0.0f, rolagemMateriais - dy);
                    rolagemObjetos = std::max(0.0f, rolagemObjetos - dy);
                } else if (painelDireito && x > rend.larguraUi() - larguraDir) {
                    rolagemExplorer = std::max(0.0f, rolagemExplorer - dy);
                    rolagemMateriais = std::max(0.0f, rolagemMateriais - dy);
                }
                return;
            }
            if (modoPlay) { moverPlay(dx, dy, x, y); return; }
            if (toques.size() >= 2) {
                float d = distanciaToques();
                if (pincaDist > 0 && d > 0)
                    camDist = clampf(camDist * pincaDist / d, 12, 260);
                pincaDist = d;
                camYaw -= dx * 0.25f;
                return;
            }
            moverArrastoCena(x, y, dx, dy);
        } else if (acao == 2 || acao == 3) {
            Toque* t = nullptr;
            for (auto& tt : toques) if (tt.id == id) t = &tt;
            if (t && !t->naUi && !modoPlay) {
                float dist = std::sqrt((x - t->xIni) * (x - t->xIni) + (y - t->yIni) * (y - t->yIni));
                if (dist < 14 && ferramenta == Ferramenta::Mover) selecionarNaTela(x, y);
            }
            toques.erase(std::remove_if(toques.begin(), toques.end(),
                [id](const Toque& tt){ return tt.id == id; }), toques.end());
            if (toques.empty()) {
                sliderAtivo = nullptr;
                pintando = false;
                arrastandoObjeto = -1;
                joystick = {0, 0};
            }
        }
    }

private:
    float distanciaToques() {
        if (toques.size() < 2) return 0;
        float dx = toques[0].x - toques[1].x, dy = toques[0].y - toques[1].y;
        return std::sqrt(dx * dx + dy * dy);
    }

    void moverPlay(float dx, float dy, float x, float y) {
        float jx = 120, jy = rend.alturaUi() - 130;
        // toque perto do joystick controla o movimento; longe gira a câmera
        float distJoy = std::sqrt((x - jx) * (x - jx) + (y - jy) * (y - jy));
        if (distJoy < 140) {
            joystick.x = clampf((x - jx) / 60.0f, -1, 1);
            joystick.y = clampf((y - jy) / 60.0f, -1, 1);
        } else {
            jogadorYaw -= dx * 0.35f;
            camPitch = clampf(camPitch + dy * 0.25f, 5, 70);
        }
    }

    void comecarArrastoCena(float x, float y) {
        Ray r = raioDaTela(x, y);
        Vec3 ponto;
        if (ferramenta == Ferramenta::Pintar || ferramenta == Ferramenta::Esculpir) {
            if (terreno.raycast(r, ponto)) {
                empurrarDesfazer();
                pintando = true;
                ultimoPontoPincel = ponto;
                aplicarPincel(ponto);
            }
            return;
        }
        if (ferramenta == Ferramenta::Mover) {
            int id = objetoNaTela(x, y);
            if (id >= 0) {
                selId = id;
                if (terreno.raycast(r, ponto)) {
                    empurrarDesfazer();
                    arrastandoObjeto = id;
                    auto* o = selecionado();
                    arrastoOffset = {o->pos.x - ponto.x, 0, o->pos.z - ponto.z};
                }
            }
        }
    }

    void moverArrastoCena(float x, float y, float dx, float dy) {
        Ray r = raioDaTela(x, y);
        Vec3 ponto;
        // atualiza indicador do pincel
        if (terreno.raycast(r, ponto)) { pontoPincel = ponto; pincelVisivel = true; }
        else pincelVisivel = false;
        if (pintando) {
            if (terreno.raycast(r, ponto)) {
                float dist = (ponto - ultimoPontoPincel).length();
                int passos = std::max(1, (int)(dist / std::max(1.0f, pincelRaio * 0.35f)));
                for (int i = 1; i <= passos; i++) {
                    Vec3 p = ultimoPontoPincel + (ponto - ultimoPontoPincel) * (i / (float)passos);
                    aplicarPincel(p);
                }
                ultimoPontoPincel = ponto;
            }
            return;
        }
        if (arrastandoObjeto >= 0) {
            if (terreno.raycast(r, ponto)) {
                for (auto& o : mapa.objetos)
                    if (o.id == arrastandoObjeto) {
                        float T = mapa.terrenoTamanho / 2 - 1;
                        float nx = ponto.x + arrastoOffset.x, nz = ponto.z + arrastoOffset.z;
                        if (snapGrade) { nx = std::round(nx / snapPasso) * snapPasso; nz = std::round(nz / snapPasso) * snapPasso; }
                        o.pos.x = clampf(nx, -T, T);
                        o.pos.z = clampf(nz, -T, T);
                    }
            }
            return;
        }
        // orbitar câmera
        camYaw -= dx * 0.32f;
        camPitch = clampf(camPitch + dy * 0.28f, 6, 82);
    }

    void aplicarPincel(Vec3 ponto) {
        if (ferramenta == Ferramenta::Pintar) {
            if (modoCaminho) terreno.suavizarCaminho(ponto.x, ponto.z, pincelRaio);
            terreno.pintarCirculo(ponto.x, ponto.z, pincelRaio, materialSel,
                                  modoCaminho ? 1.0f : pincelForca,
                                  pincelForma, pincelSuavidade);
            mapa.chaoTextura.clear();
        } else if (ferramenta == Ferramenta::Esculpir) {
            terreno.ruidoSeed = geradorSeed;
            float alvo = terreno.alturaEm(ponto.x, ponto.z);
            terreno.esculpir(ponto.x, ponto.z, pincelRaio,
                             pincelForca * (modoEsculpir <= 1 ? 1.6f : 1.0f),
                             modoEsculpir, alvo, pincelForma, pincelSuavidade);
        }
    }

    int objetoNaTela(float x, float y) {
        Ray r = raioDaTela(x, y);
        int melhor = -1;
        float melhorDist = 1e9f;
        for (auto& o : mapa.objetos) {
            Vec3 mn, mx;
            malhaDoObjeto(o, mn, mx);
            Vec3 pos{o.pos.x, baseObjeto(o), o.pos.z};
            Mat4 modelo = Mat4::compose(pos, o.rot, o.escala);
            // caixa no espaco do objeto (respeita rotacao e escala), com folga para o toque
            float d = rayCaixaOrientada(r, modelo, mn - Vec3{0.4f, 0.4f, 0.4f}, mx + Vec3{0.4f, 0.4f, 0.4f});
            if (d >= 0 && d < melhorDist) { melhorDist = d; melhor = o.id; }
        }
        return melhor;
    }
    void selecionarNaTela(float x, float y) {
        int id = objetoNaTela(x, y);
        if (id >= 0) selId = id;
    }
};

} // namespace mf
