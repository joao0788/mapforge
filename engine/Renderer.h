// MAPFORGE — renderizador OpenGL ES 3.0 da engine.
// Shaders GLSL próprios: malhas com luz/nevoa, céu procedural, água animada,
// partículas e a camada 2D da interface (retângulos + fonte bitmap própria).
#pragma once
#include "Mesh.h"
#include "../editor/MapData.h"
#include "../editor/Terrain.h"
#include <GLES3/gl3.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <cstdio>

namespace mf {

inline GLuint compilarShader(GLenum tipo, const char* fonte) {
    GLuint s = glCreateShader(tipo);
    glShaderSource(s, 1, &fonte, nullptr);
    glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024]; glGetShaderInfoLog(s, sizeof log, nullptr, log);
        fprintf(stderr, "MAPFORGE shader erro: %s\n", log);
    }
    return s;
}
inline GLuint criarPrograma(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    glAttachShader(p, compilarShader(GL_VERTEX_SHADER, vs));
    glAttachShader(p, compilarShader(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(p);
    return p;
}

struct GpuMesh {
    GLuint vao = 0, vbo = 0, ebo = 0;
    int indices = 0;
    void enviar(const MeshData& m) {
        liberar();
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, m.vertices.size() * sizeof(Vertex), m.vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.indices.size() * sizeof(uint32_t), m.indices.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)12);
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)24);
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)32);
        indices = (int)m.indices.size();
        glBindVertexArray(0);
    }
    void liberar() {
        if (vao) glDeleteVertexArrays(1, &vao);
        if (vbo) glDeleteBuffers(1, &vbo);
        if (ebo) glDeleteBuffers(1, &ebo);
        vao = vbo = ebo = 0; indices = 0;
    }
};

struct AmbienteRender {
    Vec3 dirSol{0.4f, 0.8f, 0.3f};
    Color corSol{1, 0.96f, 0.88f, 1};
    Color corAmbiente{0.42f, 0.46f, 0.52f, 1};
    Color corNevoa{0.72f, 0.82f, 0.92f, 1};
    float nevoaInicio = 90, nevoaFim = 320;
    float hora = 10.5f;
    float brilho = 1.0f;
};

class Renderer {
public:
    int largura = 1, altura = 1;   // pixels fisicos da tela
    float uiEscala = 1.0f;         // unidades logicas de UI -> pixels
    float larguraUi() const { return largura / uiEscala; }
    float alturaUi() const { return altura / uiEscala; }
    float tempo = 0;
    AmbienteRender amb;
    bool sombraOk = false;       // FBO de sombra criado e completo
    bool sombraAtiva = false;    // sombra valida neste frame
    Mat4 luzVP;
    static constexpr int SOMBRA_RES = 1536;

    void inicializar() {
        progMalha = criarPrograma(VS_MALHA, FS_MALHA);
        progCeu = criarPrograma(VS_TELA, FS_CEU);
        progAgua = criarPrograma(VS_AGUA, FS_AGUA);
        progUi = criarPrograma(VS_UI, FS_UI);
        progParticula = criarPrograma(VS_PART, FS_PART);
        progSombra = criarPrograma(VS_SOMBRA, FS_SOMBRA);
        criarSombra();
        glGenVertexArrays(1, &vaoVazio);
        // textura branca 1x1
        uint8_t branco[4] = {255, 255, 255, 255};
        texBranca = criarTextura(branco, 1, 1);
        // texturas procedurais dos materiais
        for (auto& m : materiais()) texMateriais[m.id] = texturaProcedural(m);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
    }

    // Mapa de sombras: textura de profundidade + FBO. Se algo falhar (driver),
    // sombraOk fica false e o app segue sem sombras.
    void criarSombra() {
        glGenTextures(1, &texSombra);
        glBindTexture(GL_TEXTURE_2D, texSombra);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SOMBRA_RES, SOMBRA_RES, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &fboSombra);
        glBindFramebuffer(GL_FRAMEBUFFER, fboSombra);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, texSombra, 0);
        GLenum nenhum = GL_NONE;
        glDrawBuffers(1, &nenhum); glReadBuffer(GL_NONE);
        sombraOk = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!sombraOk) fprintf(stderr, "MAPFORGE: sombras indisponiveis neste aparelho\n");
    }
    // Prepara a passada de sombra: ortografica olhando ao longo da luz, cobrindo a esfera (centro,raio)
    void comecarSombra(Vec3 centro, float raio) {
        Vec3 d = amb.dirSol.normalized();
        Vec3 olho = centro + d * (raio * 2.0f);
        Vec3 cima = std::fabs(d.y) > 0.95f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        luzVP = Mat4::multiply(Mat4::ortho(-raio, raio, -raio, raio, 0.5f, raio * 4.0f), Mat4::lookAt(olho, centro, cima));
        GLint fboAnterior = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fboAnterior); fboGuardado = (GLuint)fboAnterior;
        glBindFramebuffer(GL_FRAMEBUFFER, fboSombra);
        glViewport(0, 0, SOMBRA_RES, SOMBRA_RES);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2.0f, 4.0f);
        glUseProgram(progSombra);
        glUniformMatrix4fv(glGetUniformLocation(progSombra, "uLuzVP"), 1, GL_FALSE, luzVP.m);
    }
    void desenharMalhaSombra(const GpuMesh& m, const Mat4& modelo) {
        if (!m.vao || m.indices == 0) return;
        glUniformMatrix4fv(glGetUniformLocation(progSombra, "uModelo"), 1, GL_FALSE, modelo.m);
        glBindVertexArray(m.vao);
        glDrawElements(GL_TRIANGLES, m.indices, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }
    void terminarSombra() {
        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_FRAMEBUFFER, fboGuardado);
        glViewport(0, 0, largura, altura);
        sombraAtiva = true;
    }

    GLuint criarTextura(const uint8_t* rgba, int w, int h, bool repetir = true) {
        GLuint t; glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repetir ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repetir ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glGenerateMipmap(GL_TEXTURE_2D);
        return t;
    }
    void atualizarTextura(GLuint t, const uint8_t* rgba, int w, int h) {
        glBindTexture(GL_TEXTURE_2D, t);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    GLuint texturaProcedural(const MaterialDef& m) {
        const int S = 128;
        std::vector<uint8_t> px(S * S * 4);
        for (int j = 0; j < S; j++)
            for (int i = 0; i < S; i++) {
                Color c = corPadrao(m, i / (float)S, j / (float)S);
                uint8_t* p = &px[(j * S + i) * 4];
                p[0] = (uint8_t)(clampf(c.r,0,1)*255); p[1] = (uint8_t)(clampf(c.g,0,1)*255);
                p[2] = (uint8_t)(clampf(c.b,0,1)*255); p[3] = 255;
            }
        return criarTextura(px.data(), S, S);
    }
    GLuint texturaDoMaterial(const std::string& id) {
        auto it = texMateriais.find(id);
        return it != texMateriais.end() ? it->second : texBranca;
    }

    void comecarFrame(const Mat4& viewProj, Vec3 posCamera) {
        glViewport(0, 0, largura, altura);
        glClearColor(amb.corNevoa.r, amb.corNevoa.g, amb.corNevoa.b, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        vpAtual = viewProj; camAtual = posCamera;
        if (!locOk) { buscarLocs(); }
        desenharCeu();
    }

    // Cache das localizacoes de uniform do programa de malha (hot path)
    void buscarLocs() {
        auto L = [&](const char* n) { return glGetUniformLocation(progMalha, n); };
        lMVP = L("uMVP"); lModelo = L("uModelo"); lDirSol = L("uDirSol"); lCorSol = L("uCorSol");
        lAmbiente = L("uAmbiente"); lNevoa = L("uNevoa"); lNevoaDist = L("uNevoaDist"); lCam = L("uCam");
        lCor = L("uCor"); lUvRep = L("uUvRep"); lEmissivo = L("uEmissivo"); lBrilho = L("uBrilho");
        lTex = L("uTex"); lSombra = L("uSombra"); lLuzVP = L("uLuzVP"); lSombraOn = L("uSombraOn");
        locOk = true;
    }

    void desenharCeu() {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glUseProgram(progCeu);
        // base da câmera a partir do VP inverso simplificado: usa direção do sol e hora
        glUniform1f(glGetUniformLocation(progCeu, "uHora"), amb.hora);
        glUniform1f(glGetUniformLocation(progCeu, "uTempo"), tempo);
        glUniform3f(glGetUniformLocation(progCeu, "uDirSol"), amb.dirSol.x, amb.dirSol.y, amb.dirSol.z);
        glUniform2f(glGetUniformLocation(progCeu, "uRes"), (float)largura, (float)altura);
        // vetores da câmera (frente/direita/cima) passados pelo editor
        glUniform3f(glGetUniformLocation(progCeu, "uFrente"), frenteCam.x, frenteCam.y, frenteCam.z);
        glUniform3f(glGetUniformLocation(progCeu, "uDireita"), direitaCam.x, direitaCam.y, direitaCam.z);
        glUniform3f(glGetUniformLocation(progCeu, "uCima"), cimaCam.x, cimaCam.y, cimaCam.z);
        glBindVertexArray(vaoVazio);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }
    Vec3 frenteCam{0,0,-1}, direitaCam{1,0,0}, cimaCam{0,1,0};

    // textura==0 usa branca; corObjeto multiplica; emissivo 0..1 (neon/luz)
    void desenharMalha(const GpuMesh& m, const Mat4& modelo, GLuint textura,
                       Color corObjeto, float uvRep = 1.0f, float emissivo = 0.0f,
                       float alfa = 1.0f) {
        if (!m.vao || m.indices == 0) return;
        if (!locOk) buscarLocs();
        glUseProgram(progMalha);
        Mat4 mvp = Mat4::multiply(vpAtual, modelo);
        glUniformMatrix4fv(lMVP, 1, GL_FALSE, mvp.m);
        glUniformMatrix4fv(lModelo, 1, GL_FALSE, modelo.m);
        glUniform3f(lDirSol, amb.dirSol.x, amb.dirSol.y, amb.dirSol.z);
        glUniform3f(lCorSol, amb.corSol.r, amb.corSol.g, amb.corSol.b);
        glUniform3f(lAmbiente, amb.corAmbiente.r, amb.corAmbiente.g, amb.corAmbiente.b);
        glUniform3f(lNevoa, amb.corNevoa.r, amb.corNevoa.g, amb.corNevoa.b);
        glUniform2f(lNevoaDist, amb.nevoaInicio, amb.nevoaFim);
        glUniform3f(lCam, camAtual.x, camAtual.y, camAtual.z);
        glUniform4f(lCor, corObjeto.r, corObjeto.g, corObjeto.b, alfa);
        glUniform1f(lUvRep, uvRep);
        glUniform1f(lEmissivo, emissivo);
        glUniform1f(lBrilho, amb.brilho);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, (sombraAtiva && sombraOk) ? texSombra : texBranca);
        glUniform1i(lSombra, 1);
        glUniformMatrix4fv(lLuzVP, 1, GL_FALSE, luzVP.m);
        glUniform1f(lSombraOn, (sombraAtiva && sombraOk) ? 1.0f : 0.0f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textura ? textura : texBranca);
        glUniform1i(lTex, 0);
        if (alfa < 0.999f) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
        glBindVertexArray(m.vao);
        glDrawElements(GL_TRIANGLES, m.indices, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
        if (alfa < 0.999f) glDisable(GL_BLEND);
    }

    void desenharAgua(float tamanho, float nivel) {
        glUseProgram(progAgua);
        glUniformMatrix4fv(glGetUniformLocation(progAgua, "uVP"), 1, GL_FALSE, vpAtual.m);
        glUniform1f(glGetUniformLocation(progAgua, "uTempo"), tempo);
        glUniform1f(glGetUniformLocation(progAgua, "uNivel"), nivel);
        glUniform1f(glGetUniformLocation(progAgua, "uTamanho"), tamanho);
        glUniform3f(glGetUniformLocation(progAgua, "uCam"), camAtual.x, camAtual.y, camAtual.z);
        glUniform3f(glGetUniformLocation(progAgua, "uDirSol"), amb.dirSol.x, amb.dirSol.y, amb.dirSol.z);
        glUniform3f(glGetUniformLocation(progAgua, "uNevoa"), amb.corNevoa.r, amb.corNevoa.g, amb.corNevoa.b);
        glUniform2f(glGetUniformLocation(progAgua, "uNevoaDist"), amb.nevoaInicio, amb.nevoaFim);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE); // o plano da agua tem enrolamento horario: sem isso sumia vista de cima
        glDepthMask(GL_FALSE);
        glBindVertexArray(vaoVazio);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        glDisable(GL_BLEND);
    }

    // Linhas 3D (caixa de seleção, grade, pincel) — usa o programa de malha sem textura
    void desenharLinhas(const std::vector<Vec3>& pontos, Color cor) {
        if (pontos.empty()) return;
        MeshData m;
        for (auto& p : pontos)
            m.vertices.push_back({p.x, p.y, p.z, 0, 1, 0, 0, 0, 1, 1, 1});
        for (uint32_t i = 0; i < pontos.size(); i++) m.indices.push_back(i);
        GpuMesh g; g.enviar(m);
        glUseProgram(progMalha);
        glUniform1f(glGetUniformLocation(progMalha, "uSombraOn"), 0.0f);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // alfa da grade/gizmo agora vale
        glUniformMatrix4fv(glGetUniformLocation(progMalha, "uMVP"), 1, GL_FALSE, vpAtual.m);
        Mat4 id = Mat4::identity();
        glUniformMatrix4fv(glGetUniformLocation(progMalha, "uModelo"), 1, GL_FALSE, id.m);
        glUniform3f(glGetUniformLocation(progMalha, "uDirSol"), 0, 1, 0);
        glUniform3f(glGetUniformLocation(progMalha, "uCorSol"), 0, 0, 0);
        glUniform3f(glGetUniformLocation(progMalha, "uAmbiente"), 1, 1, 1);
        glUniform3f(glGetUniformLocation(progMalha, "uNevoa"), amb.corNevoa.r, amb.corNevoa.g, amb.corNevoa.b);
        glUniform2f(glGetUniformLocation(progMalha, "uNevoaDist"), 1e6f, 1e7f);
        glUniform3f(glGetUniformLocation(progMalha, "uCam"), camAtual.x, camAtual.y, camAtual.z);
        glUniform4f(glGetUniformLocation(progMalha, "uCor"), cor.r, cor.g, cor.b, cor.a);
        glUniform1f(glGetUniformLocation(progMalha, "uUvRep"), 1);
        glUniform1f(glGetUniformLocation(progMalha, "uEmissivo"), 1);
        glUniform1f(glGetUniformLocation(progMalha, "uBrilho"), 1);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texBranca);
        glUniform1i(glGetUniformLocation(progMalha, "uTex"), 0);
        glLineWidth(2.0f);
        glBindVertexArray(g.vao);
        glDrawElements(GL_LINES, g.indices, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
        glDisable(GL_BLEND);
        g.liberar();
    }

    void desenharParticulas(const std::vector<Vec3>& pos, Color cor, float tamanhoPx) {
        if (pos.empty()) return;
        glUseProgram(progParticula);
        glUniformMatrix4fv(glGetUniformLocation(progParticula, "uVP"), 1, GL_FALSE, vpAtual.m);
        glUniform4f(glGetUniformLocation(progParticula, "uCor"), cor.r, cor.g, cor.b, cor.a);
        glUniform1f(glGetUniformLocation(progParticula, "uTam"), tamanhoPx);
        GLuint vao, vbo;
        glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, pos.size() * sizeof(Vec3), pos.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vec3), nullptr);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDrawArrays(GL_POINTS, 0, (GLsizei)pos.size());
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glBindVertexArray(0);
        glDeleteBuffers(1, &vbo); glDeleteVertexArrays(1, &vao);
    }

    // ---------- UI 2D ----------
    struct UiVert { float x, y, r, g, b, a; };
    std::vector<UiVert> uiVerts;
    void uiRetangulo(float x, float y, float w, float h, Color c) {
        x *= uiEscala; y *= uiEscala; w *= uiEscala; h *= uiEscala;
        float x0 = x / largura * 2 - 1, x1 = (x + w) / largura * 2 - 1;
        float y0 = 1 - y / altura * 2, y1 = 1 - (y + h) / altura * 2;
        UiVert v[6] = {{x0,y0,c.r,c.g,c.b,c.a},{x1,y0,c.r,c.g,c.b,c.a},{x1,y1,c.r,c.g,c.b,c.a},
                       {x0,y0,c.r,c.g,c.b,c.a},{x1,y1,c.r,c.g,c.b,c.a},{x0,y1,c.r,c.g,c.b,c.a}};
        uiVerts.insert(uiVerts.end(), v, v + 6);
    }
    void uiBorda(float x, float y, float w, float h, Color c, float esp = 1.5f) {
        uiRetangulo(x, y, w, esp, c); uiRetangulo(x, y + h - esp, w, esp, c);
        uiRetangulo(x, y, esp, h, c); uiRetangulo(x + w - esp, y, esp, h, c);
    }
    void uiCirculo(float cx, float cy, float raio, Color c) {
        int seg = 24;
        for (int i = 0; i < seg; i++) {
            float a0 = i * 6.2831853f / seg, a1 = (i + 1) * 6.2831853f / seg;
            auto P = [&](float px, float py) {
                return UiVert{px * uiEscala / largura * 2 - 1,
                              1 - py * uiEscala / altura * 2, c.r, c.g, c.b, c.a};
            };
            uiVerts.push_back(P(cx, cy));
            uiVerts.push_back(P(cx + std::cos(a0) * raio, cy + std::sin(a0) * raio));
            uiVerts.push_back(P(cx + std::cos(a1) * raio, cy + std::sin(a1) * raio));
        }
    }
    // Metrica unica da fonte: glifo 5px de largura, avanco 5.8px,
    // pixel = tamanho/6.5. larguraTexto e uiTexto usam a MESMA conta,
    // entao texto medido nunca vaza do botao/painel.
    static float avancoFonte(float tamanho) { return tamanho / 6.5f * 5.8f; }
    float larguraTexto(const std::string& s, float tamanho) {
        if (s.empty()) return 0;
        float px = tamanho / 6.5f;
        return (float)s.size() * avancoFonte(tamanho) - (avancoFonte(tamanho) - 5 * px);
    }
    // Texto com fonte bitmap 5x6 própria (maiúsculas; acentos removidos)
    void uiTexto(float x, float y, const std::string& texto, float tamanho, Color c) {
        float px = tamanho / 6.5f;         // tamanho de cada pixel da fonte
        float avanco = avancoFonte(tamanho);
        float cx = x;
        for (char chRaw : texto) {
            char ch = chRaw;
            if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
            const char* glifo = glifoFonte(ch);
            if (glifo) {
                for (int linha = 0; linha < 6; linha++)
                    for (int col = 0; col < 5; col++)
                        if (glifo[linha * 5 + col] == '#')
                            uiRetangulo(cx + col * px, y + linha * px, px * 0.92f, px * 0.92f, c);
            }
            cx += avanco;
        }
    }
    void uiDesenhar() {
        if (uiVerts.empty()) return;
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(progUi);
        GLuint vao, vbo;
        glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, uiVerts.size() * sizeof(UiVert), uiVerts.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVert), nullptr);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(UiVert), (void*)8);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)uiVerts.size());
        glBindVertexArray(0);
        glDeleteBuffers(1, &vbo); glDeleteVertexArrays(1, &vao);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        uiVerts.clear();
    }

    static const char* glifoFonte(char c) {
        // Fonte 5x6 desenhada à mão (30 chars por glifo, '#' = pixel aceso)
        switch (c) {
            case 'A': return ".###.#...##...#######...##...#";
            case 'B': return "####.#...#####.#...##...#####.";
            case 'C': return ".#####....#....#....#.....####";
            case 'D': return "###..#..#.#...##...##..#.###..";
            case 'E': return "######....####.#....#....#####";
            case 'F': return "######....####.#....#....#....";
            case 'G': return ".#####....#....#.####...#.###.";
            case 'H': return "#...##...#######...##...##...#";
            case 'I': return ".###...#....#....#....#...###.";
            case 'J': return "..###...#....#....#.#..#..##..";
            case 'K': return "#...##..#.#.#..##...#..#.#...#";
            case 'L': return "#....#....#....#....#....#####";
            case 'M': return "#...###.#####.##.#.##...##...#";
            case 'N': return "#...###..##.#.##..###...##...#";
            case 'O': return ".###.#...##...##...##...#.###.";
            case 'P': return "####.#...#####.#....#....#....";
            case 'Q': return ".###.#...##...##.#.##..#..##.#";
            case 'R': return "####.#...#####.#.#..#..#.#...#";
            case 'S': return ".#####.....###.....#....#####.";
            case 'T': return "#####..#....#....#....#....#..";
            case 'U': return "#...##...##...##...##...#.###.";
            case 'V': return "#...##...##...##...#.#.#...#..";
            case 'W': return "#...##...##.#.########.###...#";
            case 'X': return "#...#.#.#...#...#.#.#...##...#";
            case 'Y': return "#...##...#.#.#...#....#....#..";
            case 'Z': return "#####....#...#...#...#...#####";
            case '0': return ".###.#..###.#.###..##...#.###.";
            case '1': return "..#...##....#....#....#...###.";
            case '2': return ".###.#...#....#...#...#..#####";
            case '3': return "####.....#..##.....##...#.###.";
            case '4': return "...#...##..#.#.#####...#....#.";
            case '5': return "######....####.....#....#####.";
            case '6': return ".###.#....#....####.#...#.###.";
            case '7': return "#####....#...#...#...#....#...";
            case '8': return ".###.#...#.###.#...##...#.###.";
            case '9': return ".###.#...##...#.####....#.###.";
            case '.': return "............................#.";
            case ',': return "......................#...#...";
            case ':': return ".....#................#.......";
            case '-': return "...............#####..........";
            case '+': return ".....#....#..#####..#....#....";
            case '/': return "....#....#...#...#...#...#....";
            case '(': return "...#...#....#....#....#.....#.";
            case ')': return ".#.....#....#....#....#...#...";
            case '%': return "##..###.#....#...#...#.###..##";
            case 'x': return "..............................";
            case '_': return ".........................#####";
            case '>': return "#......#......#......#......#.";
            case '<': return "....#....#....#....#....#.....";
            case '=': return "..........#####.....#####.....";
            case '!': return "..#....#....#....#.........#..";
            case '?': return ".###.#...#....#...#........#..";
            default: return nullptr;
        }
    }

private:
    GLuint progMalha = 0, progCeu = 0, progAgua = 0, progUi = 0, progParticula = 0, progSombra = 0;
    GLuint fboSombra = 0, texSombra = 0, fboGuardado = 0;
    bool locOk = false;
    GLint lMVP = -1, lModelo = -1, lDirSol = -1, lCorSol = -1, lAmbiente = -1, lNevoa = -1, lNevoaDist = -1, lCam = -1,
          lCor = -1, lUvRep = -1, lEmissivo = -1, lBrilho = -1, lTex = -1, lSombra = -1, lLuzVP = -1, lSombraOn = -1;
    GLuint vaoVazio = 0, texBranca = 0;
    std::unordered_map<std::string, GLuint> texMateriais;
    Mat4 vpAtual;
    Vec3 camAtual;

    static constexpr const char* VS_MALHA = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUv;
layout(location=3) in vec3 aCor;
uniform mat4 uMVP; uniform mat4 uModelo; uniform mat4 uLuzVP;
out vec3 vNorm; out vec2 vUv; out vec3 vCor; out vec3 vMundo; out vec4 vLuz;
void main(){
  vec4 mundo = uModelo * vec4(aPos,1.0);
  vMundo = mundo.xyz;
  vNorm = normalize(mat3(uModelo) * aNorm);
  vUv = aUv; vCor = aCor;
  vLuz = uLuzVP * mundo;
  gl_Position = uMVP * vec4(aPos,1.0);
})";
    static constexpr const char* FS_MALHA = R"(#version 300 es
precision highp float;
in vec3 vNorm; in vec2 vUv; in vec3 vCor; in vec3 vMundo; in vec4 vLuz;
uniform sampler2D uTex; uniform sampler2D uSombra;
uniform vec3 uDirSol; uniform vec3 uCorSol; uniform vec3 uAmbiente;
uniform vec3 uNevoa; uniform vec2 uNevoaDist; uniform vec3 uCam;
uniform vec4 uCor; uniform float uUvRep; uniform float uEmissivo; uniform float uBrilho;
uniform float uSombraOn;
out vec4 frag;
float sombra(vec3 n, vec3 l){
  if (uSombraOn < 0.5) return 1.0;
  vec3 p = vLuz.xyz / vLuz.w * 0.5 + 0.5;
  if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;
  float vies = max(0.0006, 0.0025 * (1.0 - max(dot(n, l), 0.0)));
  vec2 t = 1.0 / vec2(textureSize(uSombra, 0));
  float s = 0.0;
  for (int x = -1; x <= 1; x++)
    for (int y = -1; y <= 1; y++)
      s += (p.z - vies > texture(uSombra, p.xy + vec2(float(x), float(y)) * t).r) ? 0.0 : 1.0;
  return s / 9.0;
}
void main(){
  vec4 tex = texture(uTex, vUv * uUvRep);
  vec3 base = vCor * tex.rgb * uCor.rgb;
  vec3 n = normalize(vNorm);
  vec3 l = normalize(uDirSol);
  float dif = max(dot(n, l), 0.0);
  float sol = sombra(n, l);
  // luz hemisferica: topo recebe ambiente cheio, faces viradas para baixo escurecem
  float hemi = 0.72 + 0.28 * n.y;
  vec3 luz = uAmbiente * hemi + uCorSol * dif * sol;
  vec3 cor = base * luz * uBrilho;
  cor = mix(cor, base * 1.6, uEmissivo);
  float dist = length(uCam - vMundo);
  float f = smoothstep(uNevoaDist.x, uNevoaDist.y, dist);
  cor = mix(cor, uNevoa, f);
  frag = vec4(cor, uCor.a * tex.a);
})";
    static constexpr const char* VS_SOMBRA = R"(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uLuzVP; uniform mat4 uModelo;
void main(){ gl_Position = uLuzVP * uModelo * vec4(aPos, 1.0); })";
    static constexpr const char* FS_SOMBRA = R"(#version 300 es
precision mediump float;
void main(){})";
    static constexpr const char* VS_TELA = R"(#version 300 es
out vec2 vUv;
void main(){
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  vUv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.999, 1.0);
})";
    static constexpr const char* FS_CEU = R"(#version 300 es
precision mediump float;
in vec2 vUv;
uniform float uHora; uniform float uTempo;
uniform vec3 uDirSol; uniform vec2 uRes;
uniform vec3 uFrente; uniform vec3 uDireita; uniform vec3 uCima;
out vec4 frag;
float hash(vec3 p){ return fract(sin(dot(p, vec3(12.9898,78.233,45.164))) * 43758.5453); }
void main(){
  vec2 ndc = vUv * 2.0 - 1.0;
  ndc.x *= uRes.x / uRes.y;
  vec3 dir = normalize(uFrente * 1.4 + uDireita * ndc.x + uCima * ndc.y);
  float alturaSol = uDirSol.y;
  float dia = smoothstep(-0.12, 0.25, alturaSol);
  float porDoSol = (1.0 - abs(alturaSol)) * smoothstep(-0.25, 0.05, alturaSol) * (1.0 - smoothstep(0.05, 0.45, alturaSol));
  vec3 ceuDiaTopo = vec3(0.22, 0.47, 0.85);
  vec3 ceuDiaBaixo = vec3(0.74, 0.84, 0.94);
  vec3 ceuNoiteTopo = vec3(0.015, 0.025, 0.07);
  vec3 ceuNoiteBaixo = vec3(0.06, 0.08, 0.16);
  vec3 topo = mix(ceuNoiteTopo, ceuDiaTopo, dia);
  vec3 baixo = mix(ceuNoiteBaixo, ceuDiaBaixo, dia);
  float t = clamp(dir.y * 1.6 + 0.25, 0.0, 1.0);
  vec3 cor = mix(baixo, topo, pow(t, 0.75));
  cor = mix(cor, vec3(0.98, 0.52, 0.28), porDoSol * pow(1.0 - clamp(dir.y + 0.25, 0.0, 1.0), 2.0) * 0.85);
  float sol = pow(max(dot(dir, normalize(uDirSol)), 0.0), 350.0);
  cor += vec3(1.0, 0.92, 0.75) * sol * 2.2 * dia;
  cor += vec3(1.0, 0.75, 0.5) * pow(max(dot(dir, normalize(uDirSol)), 0.0), 8.0) * 0.28 * dia;
  // lua oposta ao sol
  float lua = pow(max(dot(dir, normalize(-uDirSol)), 0.0), 900.0);
  cor += vec3(0.85, 0.9, 1.0) * lua * (1.0 - dia) * 1.6;
  // estrelas
  vec3 celula = floor(dir * 90.0);
  float estrela = step(0.9985, hash(celula)) * (1.0 - dia) * smoothstep(0.02, 0.25, dir.y);
  cor += vec3(estrela) * (0.7 + 0.3 * sin(uTempo * 2.0 + hash(celula) * 40.0));
  // nuvens simples por ruído em camadas
  vec2 cuv = dir.xz / max(dir.y + 0.18, 0.08);
  float nuvem = hash(vec3(floor(cuv * 2.2 + uTempo * 0.008), 3.0));
  nuvem = smoothstep(0.62, 0.92, nuvem) * smoothstep(0.03, 0.3, dir.y) * dia;
  cor = mix(cor, vec3(1.0), nuvem * 0.35);
  frag = vec4(cor, 1.0);
})";
    static constexpr const char* VS_AGUA = R"(#version 300 es
uniform mat4 uVP; uniform float uNivel; uniform float uTamanho;
out vec3 vMundo;
void main(){
  vec2 cantos[6] = vec2[6](vec2(-1,-1), vec2(1,-1), vec2(1,1), vec2(-1,-1), vec2(1,1), vec2(-1,1));
  vec2 c = cantos[gl_VertexID];
  vec3 p = vec3(c.x * uTamanho * 0.5, uNivel, c.y * uTamanho * 0.5);
  vMundo = p;
  gl_Position = uVP * vec4(p, 1.0);
})";
    static constexpr const char* FS_AGUA = R"(#version 300 es
precision mediump float;
in vec3 vMundo;
uniform float uTempo; uniform vec3 uCam; uniform vec3 uDirSol;
uniform vec3 uNevoa; uniform vec2 uNevoaDist;
out vec4 frag;
void main(){
  float onda = sin(vMundo.x * 0.9 + uTempo * 1.7) * sin(vMundo.z * 0.8 - uTempo * 1.3);
  float onda2 = sin((vMundo.x + vMundo.z) * 0.45 + uTempo * 0.9);
  vec3 n = normalize(vec3(onda * 0.14, 1.0, onda2 * 0.14));
  vec3 vista = normalize(uCam - vMundo);
  float fresnel = pow(1.0 - max(dot(vista, n), 0.0), 2.0);
  vec3 cor = mix(vec3(0.08, 0.32, 0.52), vec3(0.45, 0.72, 0.92), fresnel * 0.8 + onda * 0.08);
  vec3 refl = reflect(-normalize(uDirSol), n);
  cor += vec3(1.0, 0.95, 0.8) * pow(max(dot(refl, vista), 0.0), 60.0) * 0.7;
  float dist = length(uCam - vMundo);
  cor = mix(cor, uNevoa, smoothstep(uNevoaDist.x, uNevoaDist.y, dist));
  frag = vec4(cor, 0.72);
})";
    static constexpr const char* VS_UI = R"(#version 300 es
layout(location=0) in vec2 aPos;
layout(location=1) in vec4 aCor;
out vec4 vCor;
void main(){ vCor = aCor; gl_Position = vec4(aPos, 0.0, 1.0); })";
    static constexpr const char* FS_UI = R"(#version 300 es
precision mediump float;
in vec4 vCor;
out vec4 frag;
void main(){ frag = vCor; })";
    static constexpr const char* VS_PART = R"(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uVP; uniform float uTam;
void main(){
  gl_Position = uVP * vec4(aPos, 1.0);
  gl_PointSize = uTam;
})";
    static constexpr const char* FS_PART = R"(#version 300 es
precision mediump float;
uniform vec4 uCor;
out vec4 frag;
void main(){
  vec2 d = gl_PointCoord - 0.5;
  if (dot(d, d) > 0.25) discard;
  frag = uCor;
})";
};

} // namespace mf
