// MAPFORGE — dados do mapa: materiais, objetos, ambiente e JSON do projeto.
// Sem dependência de OpenGL/Android: pode ser testado no host.
#pragma once
#include "../engine/Math.h"
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>

namespace mf {

// ---------- Materiais pintáveis / texturas procedurais ----------
struct MaterialDef {
    const char* id;        // identificador estável (JSON/Lua)
    const char* nome;      // nome na tela (pt-BR, ASCII para a fonte do editor)
    const char* categoria; // Natureza / Construcao / Especiais
    Color cor;             // cor base
    Color cor2;            // cor do padrão procedural
    int padrao;            // 0 liso,1 ruido,2 xadrez,3 tijolo,4 listras,5 pontos,6 grade
    const char* roblox;    // material equivalente no Roblox
};

inline const std::vector<MaterialDef>& materiais() {
    static const std::vector<MaterialDef> lista = {
        {"grama",       "Grama",        "Natureza",   {0.30f,0.62f,0.25f,1},{0.20f,0.45f,0.16f,1},1,"Grass"},
        {"grama_seca",  "Grama Seca",   "Natureza",   {0.62f,0.58f,0.28f,1},{0.48f,0.44f,0.18f,1},1,"Grass"},
        {"floresta",    "Floresta",     "Natureza",   {0.13f,0.34f,0.16f,1},{0.08f,0.22f,0.10f,1},1,"Grass"},
        {"areia",       "Areia",        "Natureza",   {0.90f,0.80f,0.55f,1},{0.80f,0.68f,0.42f,1},5,"Sand"},
        {"areia_molhada","Areia Molhada","Natureza",  {0.72f,0.60f,0.40f,1},{0.60f,0.48f,0.30f,1},5,"Sand"},
        {"terra",       "Terra",        "Natureza",   {0.45f,0.32f,0.20f,1},{0.34f,0.23f,0.14f,1},1,"Ground"},
        {"lama",        "Lama",         "Natureza",   {0.32f,0.24f,0.16f,1},{0.22f,0.16f,0.10f,1},1,"Mud"},
        {"pedra",       "Pedra",        "Natureza",   {0.52f,0.53f,0.56f,1},{0.38f,0.39f,0.42f,1},1,"Rock"},
        {"rocha",       "Rocha",        "Natureza",   {0.40f,0.38f,0.40f,1},{0.27f,0.26f,0.28f,1},1,"Slate"},
        {"neve",        "Neve",         "Natureza",   {0.94f,0.96f,1.00f,1},{0.82f,0.88f,0.98f,1},5,"Snow"},
        {"gelo",        "Gelo",         "Natureza",   {0.62f,0.84f,0.96f,1},{0.45f,0.70f,0.90f,1},4,"Ice"},
        {"concreto",    "Concreto",     "Construcao", {0.66f,0.66f,0.68f,1},{0.54f,0.54f,0.56f,1},6,"Concrete"},
        {"asfalto",     "Asfalto",      "Construcao", {0.22f,0.22f,0.24f,1},{0.15f,0.15f,0.17f,1},5,"Asphalt"},
        {"tijolo",      "Tijolo",       "Construcao", {0.62f,0.30f,0.22f,1},{0.80f,0.74f,0.66f,1},3,"Brick"},
        {"madeira",     "Madeira",      "Construcao", {0.58f,0.40f,0.24f,1},{0.44f,0.29f,0.16f,1},4,"WoodPlanks"},
        {"metal",       "Metal",        "Construcao", {0.62f,0.66f,0.72f,1},{0.44f,0.48f,0.54f,1},6,"Metal"},
        {"cascalho",    "Cascalho",     "Construcao", {0.58f,0.55f,0.50f,1},{0.40f,0.38f,0.34f,1},5,"Pebble"},
        {"telha",      "Telha",        "Construcao", {0.66f,0.34f,0.24f,1},{0.50f,0.24f,0.16f,1},4,"Brick"},
        {"lava",        "Lava",         "Especiais",  {0.95f,0.35f,0.08f,1},{0.55f,0.12f,0.04f,1},1,"CrackedLava"},
        {"agua_rasa",   "Agua Rasa",    "Especiais",  {0.25f,0.60f,0.85f,1},{0.15f,0.45f,0.72f,1},4,"Water"},
        {"cristal",     "Cristal",      "Especiais",  {0.55f,0.35f,0.95f,1},{0.38f,0.20f,0.75f,1},2,"Glass"},
        {"neon",        "Neon",         "Especiais",  {0.10f,0.95f,0.85f,1},{0.05f,0.70f,0.65f,1},6,"Neon"},
    };
    return lista;
}
inline int indiceMaterial(const std::string& id) {
    const auto& l = materiais();
    for (int i = 0; i < (int)l.size(); i++) if (id == l[i].id) return i;
    return 0;
}

// ---------- Malha importada (OBJ/STL/GLB) ----------
struct CustomMesh {
    std::string nome;
    std::vector<float> pos;    // xyz por vértice
    std::vector<float> norm;   // xyz por vértice
    std::vector<float> uv;     // uv por vértice
    std::vector<float> cor;    // rgb por vértice (opcional; vazio = cinza padrão)
    std::vector<uint32_t> idx;
    Vec3 mn{-1,-1,-1}, mx{1,1,1};
    bool vazio() const { return idx.empty(); }
};

// ---------- Objeto do mapa ----------
struct MapObject {
    int id = 0;
    std::string tipo;       // id da biblioteca ou "asset"
    std::string nome;
    Vec3 pos{0,0,0};        // y = altura extra sobre o terreno (se apoiar=true)
    Vec3 rot{0,0,0};        // graus
    Vec3 escala{1,1,1};
    Color cor{1,1,1,1};
    bool usarCor = false;
    std::string textura;    // id do material ou "img:<nome>" ou "" (nenhuma)
    float texturaRep = 1.0f;
    bool apoiar = true;     // apoia na altura do terreno
    int asset = -1;         // índice em MapData::assets quando tipo=="asset"
};

struct Environment {
    float hora = 10.5f;          // 0..24
    float nevoa = 0.25f;         // 0..1
    float nivelAgua = 0.6f;
    std::string clima = "dia";   // dia, por_do_sol, noite, chuva, neve, vulcao
    float brilho = 1.0f;
    bool sombras = true;         // sombras em tempo real (editor)
};

struct MapData {
    std::string nome = "Meu Mapa";
    int terrenoN = 65;                 // vértices por lado
    float terrenoTamanho = 128.0f;     // metros (studs no export)
    std::vector<float> alturas;        // N*N
    int pinturaN = 256;                // textura de pintura do terreno
    std::vector<uint8_t> pintura;      // RGBA pinturaN*pinturaN
    std::vector<MapObject> objetos;
    std::vector<CustomMesh> assets;
    // texturas de imagem importadas: nome -> RGBA + dimensões
    struct ImgTex { std::string nome; int w = 0, h = 0; std::vector<uint8_t> rgba; };
    std::vector<ImgTex> imagens;
    Environment ambiente;
    std::string chaoTextura;   // textura aplicada ao chao inteiro ("" = pintura)
    float chaoTexturaRep = 18.0f;
    int proximoId = 1;
};

// ---------- JSON mínimo (escrita + leitura) ----------
inline std::string jsonEscape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '"' || c == '\\') { r += '\\'; r += c; }
        else if (c == '\n') r += "\\n";
        else if ((unsigned char)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); r += b; }
        else r += c;
    }
    return r;
}
inline std::string base64Encode(const uint8_t* data, size_t n) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r; r.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = data[i] << 16;
        if (i + 1 < n) v |= data[i + 1] << 8;
        if (i + 2 < n) v |= data[i + 2];
        r += T[(v >> 18) & 63]; r += T[(v >> 12) & 63];
        r += (i + 1 < n) ? T[(v >> 6) & 63] : '=';
        r += (i + 2 < n) ? T[v & 63] : '=';
    }
    return r;
}
inline std::vector<uint8_t> base64Decode(const std::string& s) {
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    std::vector<uint8_t> r;
    int acc = 0, bits = 0;
    for (char c : s) {
        int v = val(c); if (v < 0) continue;
        acc = (acc << 6) | v; bits += 6;
        if (bits >= 8) { bits -= 8; r.push_back((uint8_t)((acc >> bits) & 0xFF)); }
    }
    return r;
}

inline std::string mapaParaJson(const MapData& m) {
    std::string s;
    char buf[256];
    s += "{\n\"formato\":\"mapforge\",\"versao\":2,\n";
    s += "\"nome\":\"" + jsonEscape(m.nome) + "\",\n";
    snprintf(buf, sizeof buf, "\"terrenoN\":%d,\"terrenoTamanho\":%.2f,\"pinturaN\":%d,\"proximoId\":%d,\n",
             m.terrenoN, m.terrenoTamanho, m.pinturaN, m.proximoId);
    s += buf;
    s += "\"alturas\":[";
    for (size_t i = 0; i < m.alturas.size(); i++) {
        if (i) s += ",";
        snprintf(buf, sizeof buf, "%.3f", m.alturas[i]); s += buf;
    }
    s += "],\n\"pintura\":\"" + base64Encode(m.pintura.data(), m.pintura.size()) + "\",\n";
    snprintf(buf, sizeof buf, "\"ambiente\":{\"hora\":%.2f,\"nevoa\":%.3f,\"nivelAgua\":%.3f,\"clima\":\"%s\",\"brilho\":%.3f,\"sombras\":%s},\n",
             m.ambiente.hora, m.ambiente.nevoa, m.ambiente.nivelAgua,
             jsonEscape(m.ambiente.clima).c_str(), m.ambiente.brilho,
             m.ambiente.sombras ? "true" : "false");
    s += buf;
    s += "\"chaoTextura\":\"" + jsonEscape(m.chaoTextura) + "\",";
    snprintf(buf, sizeof buf, "\"chaoTexturaRep\":%.2f,\n", m.chaoTexturaRep); s += buf;
    s += "\"objetos\":[";
    for (size_t i = 0; i < m.objetos.size(); i++) {
        const auto& o = m.objetos[i];
        if (i) s += ",";
        snprintf(buf, sizeof buf,
            "\n{\"id\":%d,\"tipo\":\"%s\",\"nome\":\"%s\",\"pos\":[%.3f,%.3f,%.3f],\"rot\":[%.2f,%.2f,%.2f],"
            "\"escala\":[%.3f,%.3f,%.3f],\"cor\":[%.3f,%.3f,%.3f],\"usarCor\":%s,\"textura\":\"%s\","
            "\"texturaRep\":%.2f,\"apoiar\":%s,\"asset\":%d}",
            o.id, jsonEscape(o.tipo).c_str(), jsonEscape(o.nome).c_str(),
            o.pos.x, o.pos.y, o.pos.z, o.rot.x, o.rot.y, o.rot.z,
            o.escala.x, o.escala.y, o.escala.z, o.cor.r, o.cor.g, o.cor.b,
            o.usarCor ? "true" : "false", jsonEscape(o.textura).c_str(),
            o.texturaRep, o.apoiar ? "true" : "false", o.asset);
        s += buf;
    }
    s += "],\n\"assets\":[";
    for (size_t i = 0; i < m.assets.size(); i++) {
        const auto& a = m.assets[i];
        if (i) s += ",";
        s += "\n{\"nome\":\"" + jsonEscape(a.nome) + "\",\"pos\":\"" +
             base64Encode((const uint8_t*)a.pos.data(), a.pos.size() * 4) + "\",\"norm\":\"" +
             base64Encode((const uint8_t*)a.norm.data(), a.norm.size() * 4) + "\",\"uv\":\"" +
             base64Encode((const uint8_t*)a.uv.data(), a.uv.size() * 4) + "\",\"cor\":\"" +
             base64Encode((const uint8_t*)a.cor.data(), a.cor.size() * 4) + "\",\"idx\":\"" +
             base64Encode((const uint8_t*)a.idx.data(), a.idx.size() * 4) + "\"}";
    }
    s += "],\n\"imagens\":[";
    for (size_t i = 0; i < m.imagens.size(); i++) {
        const auto& im = m.imagens[i];
        if (i) s += ",";
        snprintf(buf, sizeof buf, "\n{\"nome\":\"%s\",\"w\":%d,\"h\":%d,\"rgba\":\"",
                 jsonEscape(im.nome).c_str(), im.w, im.h);
        s += buf;
        s += base64Encode(im.rgba.data(), im.rgba.size());
        s += "\"}";
    }
    s += "]\n}\n";
    return s;
}

// Leitor JSON tolerante o bastante para o nosso formato.
struct JsonReader {
    const char* p; const char* fim;
    explicit JsonReader(const std::string& s) : p(s.data()), fim(s.data() + s.size()) {}
    void espacos() { while (p < fim && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
    bool consome(char c) { espacos(); if (p < fim && *p == c) { p++; return true; } return false; }
    std::string texto() {
        espacos(); std::string r;
        if (p >= fim || *p != '"') return r;
        p++;
        while (p < fim && *p != '"') {
            if (*p == '\\' && p + 1 < fim) {
                p++;
                if (*p == 'n') r += '\n'; else if (*p == 't') r += '\t';
                else if (*p == 'u') { r += '?'; p += 4; }
                else r += *p;
                p++;
            } else r += *p++;
        }
        if (p < fim) p++;
        return r;
    }
    // Sempre avanca pelo menos 1 caractere (arquivo corrompido nunca trava o leitor)
    double numero() {
        espacos(); if (p >= fim) return 0;
        char* e = nullptr; double v = strtod(p, &e);
        if (!e || e == p) { p++; return 0; }
        if (e > fim) e = const_cast<char*>(fim);
        p = e;
        if (!std::isfinite(v)) v = 0;
        return v;
    }
    // true quando o array terminou (consome o ']') ou o texto acabou
    bool fimArray() { espacos(); if (p >= fim) return true; if (*p == ']') { p++; return true; } return false; }
    // true quando o objeto terminou (consome o '}') ou o texto acabou
    bool fimObjeto() { espacos(); if (p >= fim) return true; if (*p == '}') { p++; return true; } return false; }
    bool booleano() {
        espacos();
        if (fim - p >= 4 && strncmp(p, "true", 4) == 0) { p += 4; return true; }
        if (fim - p >= 5 && strncmp(p, "false", 5) == 0) { p += 5; return false; }
        if (p < fim) p++;
        return false;
    }
    void pulaValor() {
        espacos(); if (p >= fim) return;
        if (*p == '"') { texto(); return; }
        if (*p == '{' || *p == '[') {
            char abre = *p, fecha = (*p == '{') ? '}' : ']'; int prof = 0;
            while (p < fim) {
                if (*p == '"') { texto(); continue; }
                if (*p == abre) prof++;
                else if (*p == fecha) { prof--; p++; if (prof == 0) return; continue; }
                p++;
            }
            return;
        }
        while (p < fim && *p != ',' && *p != '}' && *p != ']') p++;
    }
};

// Valida e corrige um mapa lido de arquivo, para um JSON corrompido ou de outra
// versao nunca causar leitura fora dos limites nem NaN na cena.
// Retorna false so se o terreno for irrecuperavel.
inline bool sanearMapa(MapData& m) {
    auto finito = [](float v, float padrao) { return std::isfinite(v) ? v : padrao; };
    if (m.terrenoN < 3 || m.terrenoN > 513) return false;
    if (!(m.terrenoTamanho >= 8.0f && m.terrenoTamanho <= 4096.0f)) return false;
    if ((int)m.alturas.size() != m.terrenoN * m.terrenoN) return false;
    for (auto& h : m.alturas) h = std::max(-200.0f, std::min(400.0f, finito(h, 0.0f)));
    if (m.pinturaN < 16 || m.pinturaN > 2048) m.pinturaN = 256;
    size_t esperado = (size_t)m.pinturaN * m.pinturaN * 4;
    if (m.pintura.size() != esperado) {
        m.pintura.assign(esperado, 255);
        for (size_t i = 0; i < esperado; i += 4) { m.pintura[i] = 77; m.pintura[i+1] = 158; m.pintura[i+2] = 64; }
    }
    // assets: tamanhos coerentes e indices dentro do intervalo
    for (auto& a : m.assets) {
        size_t nv = a.pos.size() / 3;
        a.pos.resize(nv * 3);
        for (auto& v : a.pos) v = finito(v, 0.0f);
        if (a.norm.size() != nv * 3) { a.norm.assign(nv * 3, 0.0f); for (size_t i = 0; i < nv; i++) a.norm[i*3+1] = 1.0f; }
        if (a.uv.size() != nv * 2) a.uv.assign(nv * 2, 0.0f);
        if (!a.cor.empty() && a.cor.size() != nv * 3) a.cor.clear();
        std::vector<uint32_t> bom;
        for (size_t t = 0; t + 2 < a.idx.size(); t += 3)
            if (a.idx[t] < nv && a.idx[t+1] < nv && a.idx[t+2] < nv)
                bom.insert(bom.end(), {a.idx[t], a.idx[t+1], a.idx[t+2]});
        a.idx = std::move(bom);
    }
    std::vector<MapData::ImgTex> imgs;
    for (auto& im : m.imagens)
        if (im.w > 0 && im.h > 0 && im.w <= 4096 && im.h <= 4096 && im.rgba.size() == (size_t)im.w * im.h * 4)
            imgs.push_back(std::move(im));
    m.imagens = std::move(imgs);
    int maiorId = 0;
    for (auto& o : m.objetos) {
        if (o.tipo == "asset" && (o.asset < 0 || o.asset >= (int)m.assets.size())) o.asset = -1;
        o.pos = {finito(o.pos.x, 0), finito(o.pos.y, 0), finito(o.pos.z, 0)};
        o.rot = {finito(o.rot.x, 0), finito(o.rot.y, 0), finito(o.rot.z, 0)};
        auto esc = [&](float v) { return (std::isfinite(v) && std::fabs(v) > 0.001f) ? std::max(-100.0f, std::min(100.0f, v)) : 1.0f; };
        o.escala = {esc(o.escala.x), esc(o.escala.y), esc(o.escala.z)};
        o.texturaRep = std::max(0.05f, std::min(200.0f, finito(o.texturaRep, 1.0f)));
        maiorId = std::max(maiorId, o.id);
    }
    if (m.proximoId <= maiorId) m.proximoId = maiorId + 1;
    auto& e = m.ambiente;
    e.hora = finito(e.hora, 10.5f); e.hora = e.hora - 24.0f * std::floor(e.hora / 24.0f);
    e.nevoa = std::max(0.0f, std::min(1.0f, finito(e.nevoa, 0.25f)));
    e.brilho = std::max(0.2f, std::min(3.0f, finito(e.brilho, 1.0f)));
    e.nivelAgua = std::max(-50.0f, std::min(100.0f, finito(e.nivelAgua, 0.6f)));
    m.chaoTexturaRep = std::max(0.05f, std::min(200.0f, finito(m.chaoTexturaRep, 18.0f)));
    return true;
}

inline bool mapaDeJson(const std::string& s, MapData& m) {
    JsonReader r(s);
    if (!r.consome('{')) return false;
    bool ok = false, fechado = false;
    while (r.p < r.fim) {
        r.espacos();
        if (r.consome('}')) { fechado = true; break; }
        std::string chave = r.texto();
        if (!r.consome(':')) break;
        if (chave == "nome") m.nome = r.texto();
        else if (chave == "terrenoN") m.terrenoN = (int)r.numero();
        else if (chave == "terrenoTamanho") m.terrenoTamanho = (float)r.numero();
        else if (chave == "pinturaN") m.pinturaN = (int)r.numero();
        else if (chave == "proximoId") m.proximoId = (int)r.numero();
        else if (chave == "alturas") {
            m.alturas.clear();
            if (r.consome('[')) {
                while (!r.fimArray()) { m.alturas.push_back((float)r.numero()); r.consome(','); }
            }
        } else if (chave == "pintura") m.pintura = base64Decode(r.texto());
        else if (chave == "ambiente") {
            if (r.consome('{')) while (true) {
                if (r.fimObjeto()) break;
                const char* ini0 = r.p;
                std::string k = r.texto(); r.consome(':');
                if (r.p == ini0) { r.p++; continue; }
                if (k == "hora") m.ambiente.hora = (float)r.numero();
                else if (k == "nevoa") m.ambiente.nevoa = (float)r.numero();
                else if (k == "nivelAgua") m.ambiente.nivelAgua = (float)r.numero();
                else if (k == "clima") m.ambiente.clima = r.texto();
                else if (k == "brilho") m.ambiente.brilho = (float)r.numero();
                else if (k == "sombras") m.ambiente.sombras = r.booleano();
                else r.pulaValor();
                r.consome(',');
            }
        } else if (chave == "objetos") {
            m.objetos.clear();
            if (r.consome('[')) while (!r.fimArray()) {
                MapObject o; const char* iniObj = r.p;
                if (r.consome('{')) while (true) {
                    if (r.fimObjeto()) break;
                    const char* ini1 = r.p;
                    std::string k = r.texto(); r.consome(':');
                    if (r.p == ini1) { r.p++; continue; }
                    auto vec3 = [&]() { Vec3 v; if (r.consome('[')) { v.x=(float)r.numero(); r.consome(','); v.y=(float)r.numero(); r.consome(','); v.z=(float)r.numero(); r.consome(']'); } return v; };
                    if (k == "id") o.id = (int)r.numero();
                    else if (k == "tipo") o.tipo = r.texto();
                    else if (k == "nome") o.nome = r.texto();
                    else if (k == "pos") o.pos = vec3();
                    else if (k == "rot") o.rot = vec3();
                    else if (k == "escala") o.escala = vec3();
                    else if (k == "cor") { Vec3 c = vec3(); o.cor = {c.x, c.y, c.z, 1}; }
                    else if (k == "usarCor") o.usarCor = r.booleano();
                    else if (k == "textura") o.textura = r.texto();
                    else if (k == "texturaRep") o.texturaRep = (float)r.numero();
                    else if (k == "apoiar") o.apoiar = r.booleano();
                    else if (k == "asset") o.asset = (int)r.numero();
                    else r.pulaValor();
                    r.consome(',');
                }
                if (r.p == iniObj) { r.p++; continue; }
                m.objetos.push_back(o);
                r.consome(',');
            }
        } else if (chave == "assets") {
            m.assets.clear();
            if (r.consome('[')) while (!r.fimArray()) {
                CustomMesh a; const char* iniAsset = r.p;
                if (r.consome('{')) while (true) {
                    if (r.fimObjeto()) break;
                    const char* ini2 = r.p;
                    std::string k = r.texto(); r.consome(':');
                    if (r.p == ini2) { r.p++; continue; }
                    if (k == "nome") a.nome = r.texto();
                    else if (k == "pos" || k == "norm" || k == "uv" || k == "idx" || k == "cor") {
                        auto bytes = base64Decode(r.texto());
                        if (k == "idx") { a.idx.resize(bytes.size() / 4); memcpy(a.idx.data(), bytes.data(), a.idx.size() * 4); }
                        else {
                            std::vector<float>& dst = (k == "pos") ? a.pos : (k == "norm") ? a.norm
                                                     : (k == "cor") ? a.cor : a.uv;
                            dst.resize(bytes.size() / 4); memcpy(dst.data(), bytes.data(), dst.size() * 4);
                        }
                    } else r.pulaValor();
                    r.consome(',');
                }
                // recalcula limites
                if (!a.pos.empty()) {
                    a.mn = {a.pos[0], a.pos[1], a.pos[2]}; a.mx = a.mn;
                    for (size_t i = 0; i + 2 < a.pos.size(); i += 3) {
                        a.mn.x = std::min(a.mn.x, a.pos[i]); a.mx.x = std::max(a.mx.x, a.pos[i]);
                        a.mn.y = std::min(a.mn.y, a.pos[i+1]); a.mx.y = std::max(a.mx.y, a.pos[i+1]);
                        a.mn.z = std::min(a.mn.z, a.pos[i+2]); a.mx.z = std::max(a.mx.z, a.pos[i+2]);
                    }
                }
                if (r.p == iniAsset) { r.p++; continue; }
                m.assets.push_back(std::move(a));
                r.consome(',');
            }
        } else if (chave == "imagens") {
            m.imagens.clear();
            if (r.consome('[')) while (!r.fimArray()) {
                MapData::ImgTex im; const char* iniImg = r.p;
                if (r.consome('{')) while (true) {
                    if (r.fimObjeto()) break;
                    const char* ini3 = r.p;
                    std::string k = r.texto(); r.consome(':');
                    if (r.p == ini3) { r.p++; continue; }
                    if (k == "nome") im.nome = r.texto();
                    else if (k == "w") im.w = (int)r.numero();
                    else if (k == "h") im.h = (int)r.numero();
                    else if (k == "rgba") im.rgba = base64Decode(r.texto());
                    else r.pulaValor();
                    r.consome(',');
                }
                if (r.p == iniImg) { r.p++; continue; }
                m.imagens.push_back(std::move(im));
                r.consome(',');
            }
        } else if (chave == "chaoTextura") m.chaoTextura = r.texto();
        else if (chave == "chaoTexturaRep") m.chaoTexturaRep = (float)r.numero();
        else if (chave == "formato") { ok = (r.texto() == "mapforge"); }
        else r.pulaValor();
        r.consome(',');
    }
    if (!ok || !fechado) return false; // arquivo cortado no meio nao e aceito
    return sanearMapa(m);
}

} // namespace mf
