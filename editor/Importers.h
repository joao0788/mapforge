// MAPFORGE — importadores de assets 3D: OBJ, STL (ASCII/binário) e GLB básico.
// Lógica pura, testável no host.
#pragma once
#include "MapData.h"
#include <sstream>
#include <unordered_map>
#include <cmath>
#include <functional>

namespace mf {

inline void normalizarAsset(CustomMesh& a, float alturaAlvo = 4.0f) {
    if (a.pos.empty()) return;
    a.mn = {a.pos[0], a.pos[1], a.pos[2]}; a.mx = a.mn;
    for (size_t i = 0; i + 2 < a.pos.size(); i += 3) {
        a.mn.x = std::min(a.mn.x, a.pos[i]);   a.mx.x = std::max(a.mx.x, a.pos[i]);
        a.mn.y = std::min(a.mn.y, a.pos[i+1]); a.mx.y = std::max(a.mx.y, a.pos[i+1]);
        a.mn.z = std::min(a.mn.z, a.pos[i+2]); a.mx.z = std::max(a.mx.z, a.pos[i+2]);
    }
    Vec3 centro{(a.mn.x + a.mx.x) / 2, a.mn.y, (a.mn.z + a.mx.z) / 2};
    float altura = std::max(0.001f, a.mx.y - a.mn.y);
    float maior = std::max({a.mx.x - a.mn.x, altura, a.mx.z - a.mn.z});
    float s = alturaAlvo / std::max(altura, maior * 0.6f);
    for (size_t i = 0; i + 2 < a.pos.size(); i += 3) {
        a.pos[i]   = (a.pos[i]   - centro.x) * s;
        a.pos[i+1] = (a.pos[i+1] - centro.y) * s;
        a.pos[i+2] = (a.pos[i+2] - centro.z) * s;
    }
    a.mn = {(a.mn.x - centro.x) * s, 0, (a.mn.z - centro.z) * s};
    a.mx = {(a.mx.x - centro.x) * s, altura * s, (a.mx.z - centro.z) * s};
}

inline void recalcularNormais(CustomMesh& a) {
    size_t nv = a.pos.size() / 3;
    a.norm.assign(nv * 3, 0.0f);
    for (size_t t = 0; t + 2 < a.idx.size(); t += 3) {
        uint32_t i0 = a.idx[t], i1 = a.idx[t+1], i2 = a.idx[t+2];
        if (i0 >= nv || i1 >= nv || i2 >= nv) continue;
        Vec3 p0{a.pos[i0*3], a.pos[i0*3+1], a.pos[i0*3+2]};
        Vec3 p1{a.pos[i1*3], a.pos[i1*3+1], a.pos[i1*3+2]};
        Vec3 p2{a.pos[i2*3], a.pos[i2*3+1], a.pos[i2*3+2]};
        Vec3 n = cross(p1 - p0, p2 - p0);
        for (uint32_t ii : {i0, i1, i2}) {
            a.norm[ii*3] += n.x; a.norm[ii*3+1] += n.y; a.norm[ii*3+2] += n.z;
        }
    }
    for (size_t i = 0; i < nv; i++) {
        Vec3 n{a.norm[i*3], a.norm[i*3+1], a.norm[i*3+2]};
        n = n.normalized();
        a.norm[i*3] = n.x; a.norm[i*3+1] = n.y; a.norm[i*3+2] = n.z;
    }
    if (a.uv.size() != nv * 2) a.uv.assign(nv * 2, 0.0f);
}

// Agrupa vertices numa grade de celulas de lado `celula` (clustering). Solda
// vertices duplicados e remove triangulos degenerados. Mantem a forma geral.
inline CustomMesh agruparVertices(const CustomMesh& a, float celula) {
    CustomMesh r; r.nome = a.nome;
    size_t nv = a.pos.size() / 3;
    if (nv == 0 || celula <= 0) return r;
    Vec3 mn{a.pos[0], a.pos[1], a.pos[2]};
    for (size_t i = 0; i < nv; i++) {
        mn.x = std::min(mn.x, a.pos[i*3]); mn.y = std::min(mn.y, a.pos[i*3+1]); mn.z = std::min(mn.z, a.pos[i*3+2]);
    }
    bool temCor = a.cor.size() == nv * 3, temUv = a.uv.size() == nv * 2;
    std::unordered_map<uint64_t, uint32_t> mapa;
    std::vector<uint32_t> destino(nv);
    std::vector<float> soma; std::vector<float> somaCor; std::vector<int> cont;
    for (size_t i = 0; i < nv; i++) {
        uint64_t ix = (uint64_t)std::max(0.0f, (a.pos[i*3]   - mn.x) / celula);
        uint64_t iy = (uint64_t)std::max(0.0f, (a.pos[i*3+1] - mn.y) / celula);
        uint64_t iz = (uint64_t)std::max(0.0f, (a.pos[i*3+2] - mn.z) / celula);
        uint64_t chave = (ix & 0x1FFFFF) | ((iy & 0x1FFFFF) << 21) | ((iz & 0x1FFFFF) << 42);
        auto it = mapa.find(chave);
        uint32_t id;
        if (it == mapa.end()) {
            id = (uint32_t)cont.size();
            mapa[chave] = id;
            cont.push_back(0);
            soma.insert(soma.end(), {0, 0, 0});
            if (temCor) somaCor.insert(somaCor.end(), {0, 0, 0});
            if (temUv) r.uv.insert(r.uv.end(), {a.uv[i*2], a.uv[i*2+1]});
        } else id = it->second;
        destino[i] = id; cont[id]++;
        soma[id*3] += a.pos[i*3]; soma[id*3+1] += a.pos[i*3+1]; soma[id*3+2] += a.pos[i*3+2];
        if (temCor) { somaCor[id*3] += a.cor[i*3]; somaCor[id*3+1] += a.cor[i*3+1]; somaCor[id*3+2] += a.cor[i*3+2]; }
    }
    r.pos.resize(cont.size() * 3);
    if (temCor) r.cor.resize(cont.size() * 3);
    for (size_t i = 0; i < cont.size(); i++) {
        float inv = 1.0f / std::max(1, cont[i]);
        for (int k = 0; k < 3; k++) { r.pos[i*3+k] = soma[i*3+k] * inv; if (temCor) r.cor[i*3+k] = somaCor[i*3+k] * inv; }
    }
    for (size_t t = 0; t + 2 < a.idx.size(); t += 3) {
        if (a.idx[t] >= nv || a.idx[t+1] >= nv || a.idx[t+2] >= nv) continue;
        uint32_t i0 = destino[a.idx[t]], i1 = destino[a.idx[t+1]], i2 = destino[a.idx[t+2]];
        if (i0 == i1 || i1 == i2 || i0 == i2) continue;
        r.idx.insert(r.idx.end(), {i0, i1, i2});
    }
    return r;
}

// Limita triangulos para nao travar o celular: reduz por agrupamento de vertices
// (preserva a silhueta; o antigo corte por amostragem abria buracos no modelo).
inline void simplificar(CustomMesh& a, size_t maxTri = 60000) {
    size_t tri = a.idx.size() / 3;
    if (tri <= maxTri || a.pos.size() < 9) return;
    Vec3 mn{a.pos[0], a.pos[1], a.pos[2]}, mx = mn;
    for (size_t i = 0; i + 2 < a.pos.size(); i += 3) {
        mn.x = std::min(mn.x, a.pos[i]); mx.x = std::max(mx.x, a.pos[i]);
        mn.y = std::min(mn.y, a.pos[i+1]); mx.y = std::max(mx.y, a.pos[i+1]);
        mn.z = std::min(mn.z, a.pos[i+2]); mx.z = std::max(mx.z, a.pos[i+2]);
    }
    float ext = std::max({mx.x - mn.x, mx.y - mn.y, mx.z - mn.z, 1e-4f});
    float g = std::sqrt((float)maxTri);               // celulas por eixo (chute inicial)
    CustomMesh melhor;
    for (int it = 0; it < 10; it++) {
        CustomMesh t = agruparVertices(a, ext / g);
        size_t nt = t.idx.size() / 3;
        if (nt > 0 && nt <= maxTri) { melhor = std::move(t); break; }
        if (nt == 0) { g *= 1.6f; continue; }
        g *= std::max(0.5f, std::sqrt((float)maxTri / (float)nt) * 0.92f);
    }
    if (melhor.idx.empty()) { // ultimo recurso: amostragem (garante o limite)
        size_t passo = (tri + maxTri - 1) / maxTri;
        std::vector<uint32_t> novo;
        for (size_t t = 0; t < tri; t += passo)
            novo.insert(novo.end(), {a.idx[t*3], a.idx[t*3+1], a.idx[t*3+2]});
        a.idx = std::move(novo);
        return;
    }
    std::string nome = a.nome;
    a = std::move(melhor); a.nome = nome;
    recalcularNormais(a);
}

inline bool importarObj(const std::string& texto, const std::string& nome, CustomMesh& saida, std::string& erro) {
    std::vector<Vec3> vs; std::vector<Vec2> vts; std::vector<Vec3> vns;
    std::vector<Vec3> vcores; bool temCoresObj = false;
    std::unordered_map<std::string, uint32_t> cache;
    saida = CustomMesh(); saida.nome = nome;
    std::istringstream in(texto);
    std::string linha;
    auto vertice = [&](const std::string& chave) -> uint32_t {
        auto it = cache.find(chave);
        if (it != cache.end()) return it->second;
        int vi = 0, ti = 0, ni = 0;
        // formatos: v, v/vt, v//vn, v/vt/vn
        std::string partes[3]; int np = 0; size_t ini = 0;
        for (size_t i = 0; i <= chave.size() && np < 3; i++) {
            if (i == chave.size() || chave[i] == '/') { partes[np++] = chave.substr(ini, i - ini); ini = i + 1; }
        }
        vi = atoi(partes[0].c_str());
        if (np > 1 && !partes[1].empty()) ti = atoi(partes[1].c_str());
        if (np > 2 && !partes[2].empty()) ni = atoi(partes[2].c_str());
        auto resolver = [](int idx, size_t total) -> int {
            if (idx < 0) idx = (int)total + idx + 1;
            return idx - 1;
        };
        int v = resolver(vi, vs.size());
        Vec3 p = (v >= 0 && v < (int)vs.size()) ? vs[v] : Vec3{};
        saida.pos.insert(saida.pos.end(), {p.x, p.y, p.z});
        Vec3 cv = (v >= 0 && v < (int)vcores.size()) ? vcores[v] : Vec3{0.85f, 0.85f, 0.88f};
        saida.cor.insert(saida.cor.end(), {cv.x, cv.y, cv.z});
        int t = ti ? resolver(ti, vts.size()) : -1;
        Vec2 uv = (t >= 0 && t < (int)vts.size()) ? vts[t] : Vec2{p.x * 0.25f, p.z * 0.25f};
        saida.uv.insert(saida.uv.end(), {uv.x, uv.y});
        int nn = ni ? resolver(ni, vns.size()) : -1;
        Vec3 nrm = (nn >= 0 && nn < (int)vns.size()) ? vns[nn] : Vec3{0, 1, 0};
        saida.norm.insert(saida.norm.end(), {nrm.x, nrm.y, nrm.z});
        uint32_t id = (uint32_t)(saida.pos.size() / 3 - 1);
        cache[chave] = id;
        return id;
    };
    bool temNormais = false;
    while (std::getline(in, linha)) {
        if (linha.rfind("v ", 0) == 0) {
            Vec3 v; float rgb[3] = {0.85f, 0.85f, 0.88f};
            int lidos = sscanf(linha.c_str() + 2, "%f %f %f %f %f %f", &v.x, &v.y, &v.z, &rgb[0], &rgb[1], &rgb[2]);
            vs.push_back(v);
            if (lidos >= 6) { temCoresObj = true; vcores.push_back({rgb[0], rgb[1], rgb[2]}); }
            else vcores.push_back({0.85f, 0.85f, 0.88f});
        } else if (linha.rfind("vt ", 0) == 0) {
            Vec2 t; sscanf(linha.c_str() + 3, "%f %f", &t.x, &t.y); vts.push_back(t);
        } else if (linha.rfind("vn ", 0) == 0) {
            Vec3 n; sscanf(linha.c_str() + 3, "%f %f %f", &n.x, &n.y, &n.z); vns.push_back(n); temNormais = true;
        } else if (linha.rfind("f ", 0) == 0) {
            std::istringstream fl(linha.substr(2));
            std::string tok; std::vector<uint32_t> face;
            while (fl >> tok) face.push_back(vertice(tok));
            for (size_t i = 2; i < face.size(); i++) { // triangula leque
                saida.idx.push_back(face[0]); saida.idx.push_back(face[i-1]); saida.idx.push_back(face[i]);
            }
        }
    }
    if (saida.idx.empty()) { erro = "OBJ sem faces validas"; return false; }
    if (!temCoresObj) saida.cor.clear();
    simplificar(saida);
    if (!temNormais) recalcularNormais(saida);
    normalizarAsset(saida);
    return true;
}

inline bool importarStl(const std::vector<uint8_t>& dados, const std::string& nome, CustomMesh& saida, std::string& erro) {
    saida = CustomMesh(); saida.nome = nome;
    auto addTri = [&](Vec3 a, Vec3 b, Vec3 c) {
        uint32_t base = (uint32_t)(saida.pos.size() / 3);
        for (Vec3 p : {a, b, c}) {
            saida.pos.insert(saida.pos.end(), {p.x, p.y, p.z});
            saida.uv.insert(saida.uv.end(), {p.x * 0.25f, p.z * 0.25f});
            saida.norm.insert(saida.norm.end(), {0, 1, 0});
        }
        saida.idx.insert(saida.idx.end(), {base, base + 1, base + 2});
    };
    bool binario = false;
    if (dados.size() >= 84) {
        uint32_t ntri; memcpy(&ntri, dados.data() + 80, 4);
        if (84 + (size_t)ntri * 50 == dados.size()) binario = true;
    }
    if (binario) {
        uint32_t ntri; memcpy(&ntri, dados.data() + 80, 4);
        size_t passo = ntri > 60000 ? (ntri + 59999) / 60000 : 1;
        for (uint32_t t = 0; t < ntri; t += (uint32_t)passo) {
            const uint8_t* p = dados.data() + 84 + (size_t)t * 50 + 12;
            float f[9]; memcpy(f, p, 36);
            addTri({f[0],f[1],f[2]}, {f[3],f[4],f[5]}, {f[6],f[7],f[8]});
        }
    } else {
        std::string texto(dados.begin(), dados.end());
        std::istringstream in(texto); std::string tok;
        std::vector<Vec3> verts;
        while (in >> tok) {
            if (tok == "vertex") { Vec3 v; in >> v.x >> v.y >> v.z; verts.push_back(v); }
        }
        for (size_t i = 0; i + 2 < verts.size(); i += 3) addTri(verts[i], verts[i+1], verts[i+2]);
        simplificar(saida);
    }
    if (saida.idx.empty()) { erro = "STL sem triangulos validos"; return false; }
    recalcularNormais(saida);
    normalizarAsset(saida);
    return true;
}

// ---------- JSON DOM minimo (so para ler o JSON do GLB) ----------
struct JVal {
    enum Tipo { Nulo, Bool, Num, Str, Arr, Obj } tipo = Nulo;
    double num = 0; bool b = false; std::string str;
    std::vector<JVal> arr;
    std::vector<std::pair<std::string, JVal>> obj;
    const JVal* get(const char* k) const {
        if (tipo != Obj) return nullptr;
        for (auto& kv : obj) if (kv.first == k) return &kv.second;
        return nullptr;
    }
    double numOr(const char* k, double padrao) const {
        const JVal* v = get(k); return (v && v->tipo == Num) ? v->num : padrao;
    }
    bool ehArr() const { return tipo == Arr; }
};
struct JParser {
    const std::string& s; size_t i = 0; bool ok = true;
    explicit JParser(const std::string& txt) : s(txt) {}
    void esp() { while (i < s.size() && (s[i]==' '||s[i]=='\n'||s[i]=='\r'||s[i]=='\t')) i++; }
    std::string texto() {
        std::string r; i++; // aspas de abertura
        while (i < s.size() && s[i] != '"') {
            if (s[i] == '\\' && i + 1 < s.size()) {
                i++;
                switch (s[i]) {
                    case 'n': r += '\n'; break; case 't': r += '\t'; break; case 'r': r += '\r'; break;
                    case 'b': r += '\b'; break; case 'f': r += '\f'; break;
                    case 'u': r += '?'; i += 4; break;
                    default: r += s[i];
                }
                i++;
            } else r += s[i++];
        }
        if (i < s.size()) i++;
        return r;
    }
    JVal valor(int prof = 0) {
        JVal v; esp();
        if (i >= s.size() || prof > 48) { ok = false; return v; }
        char c = s[i];
        if (c == '{') {
            v.tipo = JVal::Obj; i++;
            while (true) {
                esp(); if (i >= s.size()) { ok = false; break; }
                if (s[i] == '}') { i++; break; }
                if (s[i] == ',') { i++; continue; }
                if (s[i] != '"') { ok = false; break; }
                std::string k = texto(); esp();
                if (i >= s.size() || s[i] != ':') { ok = false; break; }
                i++;
                JVal filho = valor(prof + 1);
                if (!ok) break;
                v.obj.emplace_back(std::move(k), std::move(filho));
            }
        } else if (c == '[') {
            v.tipo = JVal::Arr; i++;
            while (true) {
                esp(); if (i >= s.size()) { ok = false; break; }
                if (s[i] == ']') { i++; break; }
                if (s[i] == ',') { i++; continue; }
                JVal filho = valor(prof + 1);
                if (!ok) break;
                v.arr.push_back(std::move(filho));
            }
        } else if (c == '"') { v.tipo = JVal::Str; v.str = texto(); }
        else if (s.compare(i, 4, "true") == 0) { v.tipo = JVal::Bool; v.b = true; i += 4; }
        else if (s.compare(i, 5, "false") == 0) { v.tipo = JVal::Bool; v.b = false; i += 5; }
        else if (s.compare(i, 4, "null") == 0) { i += 4; }
        else {
            char* e = nullptr; double d = strtod(s.c_str() + i, &e);
            if (!e || e == s.c_str() + i) { ok = false; return v; }
            v.tipo = JVal::Num; v.num = d; i = (size_t)(e - s.c_str());
        }
        return v;
    }
};

// Matriz de rotacao (column-major) a partir de quaternion
inline Mat4 matrizDeQuat(float x, float y, float z, float w) {
    float n = std::sqrt(x*x + y*y + z*z + w*w);
    if (n < 1e-8f) return Mat4();
    x /= n; y /= n; z /= n; w /= n;
    Mat4 r;
    r.m[0] = 1 - 2*(y*y + z*z); r.m[1] = 2*(x*y + z*w);     r.m[2] = 2*(x*z - y*w);
    r.m[4] = 2*(x*y - z*w);     r.m[5] = 1 - 2*(x*x + z*z); r.m[6] = 2*(y*z + x*w);
    r.m[8] = 2*(x*z + y*w);     r.m[9] = 2*(y*z - x*w);     r.m[10] = 1 - 2*(x*x + y*y);
    return r;
}

// GLB/glTF 2.0: percorre a cena (nos + transformacoes), junta todas as malhas e
// primitivas de triangulos, le NORMAL/UV/COR e a cor base do material, respeita
// byteStride, tipos normalizados e indices de 8/16/32 bits.
inline bool importarGlb(const std::vector<uint8_t>& dados, const std::string& nome, CustomMesh& saida, std::string& erro) {
    saida = CustomMesh(); saida.nome = nome;
    if (dados.size() < 20 || memcmp(dados.data(), "glTF", 4) != 0) { erro = "Arquivo nao e GLB"; return false; }
    // chunks: JSON (0x4E4F534A) e BIN (0x004E4942), em qualquer ordem
    std::string json; std::vector<uint8_t> binExtra; const uint8_t* bin = nullptr; size_t binLen = 0;
    size_t off = 12;
    while (off + 8 <= dados.size()) {
        uint32_t len, tipo; memcpy(&len, dados.data() + off, 4); memcpy(&tipo, dados.data() + off + 4, 4);
        size_t ini = off + 8;
        if (ini + (size_t)len > dados.size()) {
            if (tipo == 0x4E4F534Au) { erro = "GLB truncado"; return false; }
            len = (uint32_t)(dados.size() - ini);
        }
        if (tipo == 0x4E4F534Au && json.empty()) json.assign((const char*)dados.data() + ini, len);
        else if (tipo == 0x004E4942u && !bin) { bin = dados.data() + ini; binLen = len; }
        off = ini + ((size_t)len + 3) / 4 * 4;
    }
    if (json.empty()) { erro = "GLB sem JSON"; return false; }
    JParser jp(json); JVal raiz = jp.valor();
    if (!jp.ok || raiz.tipo != JVal::Obj) { erro = "JSON do GLB invalido"; return false; }
    // buffer 0 embutido como data URI (raro em GLB, comum em .gltf)
    if (!bin) {
        const JVal* bufs = raiz.get("buffers");
        if (bufs && bufs->ehArr() && !bufs->arr.empty()) {
            const JVal* uri = bufs->arr[0].get("uri");
            if (uri && uri->tipo == JVal::Str) {
                size_t v = uri->str.find("base64,");
                if (v != std::string::npos) { binExtra = base64Decode(uri->str.substr(v + 7)); bin = binExtra.data(); binLen = binExtra.size(); }
            }
        }
    }
    if (!bin) { erro = "GLB sem buffer binario"; return false; }
    const JVal* accs = raiz.get("accessors");
    const JVal* bvs = raiz.get("bufferViews");
    const JVal* meshes = raiz.get("meshes");
    if (!accs || !bvs || !meshes || !accs->ehArr() || !bvs->ehArr() || !meshes->ehArr()) {
        erro = "GLB sem malhas"; return false;
    }
    auto tamComp = [](int t) -> int {
        switch (t) { case 5120: case 5121: return 1; case 5122: case 5123: return 2; case 5125: case 5126: return 4; default: return 0; }
    };
    auto numComps = [](const std::string& t) -> int {
        if (t == "SCALAR") return 1;
        if (t == "VEC2") return 2;
        if (t == "VEC3") return 3;
        if (t == "VEC4") return 4;
        return 0;
    };
    // le um accessor como floats (comps pedidos <= comps do accessor)
    auto lerAcessor = [&](int id, int comps, std::vector<float>& out) -> bool {
        out.clear();
        if (id < 0 || id >= (int)accs->arr.size()) return false;
        const JVal& ac = accs->arr[id];
        int bvId = (int)ac.numOr("bufferView", -1);
        int tipoComp = (int)ac.numOr("componentType", 0), count = (int)ac.numOr("count", 0);
        bool norm = ac.get("normalized") && ac.get("normalized")->b;
        const JVal* tp = ac.get("type"); int cAcc = tp ? numComps(tp->str) : 0;
        int cs = tamComp(tipoComp);
        if (bvId < 0 || bvId >= (int)bvs->arr.size() || cs == 0 || cAcc < comps || count <= 0) return false;
        const JVal& bv = bvs->arr[bvId];
        size_t bvOff = (size_t)bv.numOr("byteOffset", 0), bvLen = (size_t)bv.numOr("byteLength", 0);
        size_t stride = (size_t)bv.numOr("byteStride", 0);
        if (stride == 0) stride = (size_t)cAcc * cs;
        size_t base = bvOff + (size_t)ac.numOr("byteOffset", 0);
        size_t fimBv = std::min(binLen, bvOff + bvLen);
        if (base + stride * (size_t)(count - 1) + (size_t)cAcc * cs > fimBv) return false;
        out.resize((size_t)count * comps);
        for (int e = 0; e < count; e++)
            for (int c = 0; c < comps; c++) {
                const uint8_t* q = bin + base + stride * e + (size_t)c * cs;
                float v = 0;
                switch (tipoComp) {
                    case 5126: memcpy(&v, q, 4); break;
                    case 5120: { int8_t x; memcpy(&x, q, 1); v = norm ? std::max(x / 127.0f, -1.0f) : x; break; }
                    case 5121: { uint8_t x = *q; v = norm ? x / 255.0f : x; break; }
                    case 5122: { int16_t x; memcpy(&x, q, 2); v = norm ? std::max(x / 32767.0f, -1.0f) : x; break; }
                    case 5123: { uint16_t x; memcpy(&x, q, 2); v = norm ? x / 65535.0f : x; break; }
                    case 5125: { uint32_t x; memcpy(&x, q, 4); v = (float)x; break; }
                }
                out[(size_t)e * comps + c] = v;
            }
        return true;
    };
    auto lerIndices = [&](int id, std::vector<uint32_t>& out) -> bool {
        std::vector<float> f;
        // indices de 32 bits perdem precisao em float: le direto
        out.clear();
        if (id < 0 || id >= (int)accs->arr.size()) return false;
        const JVal& ac = accs->arr[id];
        int bvId = (int)ac.numOr("bufferView", -1), tipoComp = (int)ac.numOr("componentType", 0), count = (int)ac.numOr("count", 0);
        int cs = tamComp(tipoComp);
        if (bvId < 0 || bvId >= (int)bvs->arr.size() || cs == 0 || tipoComp == 5126 || count <= 0) return false;
        const JVal& bv = bvs->arr[bvId];
        size_t bvOff = (size_t)bv.numOr("byteOffset", 0), bvLen = (size_t)bv.numOr("byteLength", 0);
        size_t stride = (size_t)bv.numOr("byteStride", 0); if (stride == 0) stride = cs;
        size_t base = bvOff + (size_t)ac.numOr("byteOffset", 0);
        if (base + stride * (size_t)(count - 1) + cs > std::min(binLen, bvOff + bvLen)) return false;
        out.resize(count);
        for (int e = 0; e < count; e++) {
            const uint8_t* q = bin + base + stride * e;
            uint32_t v = 0;
            if (cs == 1) v = *q; else if (cs == 2) { uint16_t x; memcpy(&x, q, 2); v = x; } else memcpy(&v, q, 4);
            out[e] = v;
        }
        return true;
    };
    const JVal* nos = raiz.get("nodes");
    const JVal* mats = raiz.get("materials");
    bool faltouNormal = false;
    size_t trianguloTotal = 0;
    const size_t LIMITE_VERT = 2000000;

    auto adicionarMalha = [&](int meshId, const Mat4& mundo) {
        if (meshId < 0 || meshId >= (int)meshes->arr.size()) return;
        const JVal* prims = meshes->arr[meshId].get("primitives");
        if (!prims || !prims->ehArr()) return;
        Mat4 inv = inversaAfim(mundo);
        float det = mundo.m[0]*(mundo.m[5]*mundo.m[10]-mundo.m[9]*mundo.m[6])
                  - mundo.m[4]*(mundo.m[1]*mundo.m[10]-mundo.m[9]*mundo.m[2])
                  + mundo.m[8]*(mundo.m[1]*mundo.m[6]-mundo.m[5]*mundo.m[2]);
        for (const JVal& pr : prims->arr) {
            int modo = (int)pr.numOr("mode", 4);
            if (modo != 4 && modo != 5 && modo != 6) continue;
            const JVal* at = pr.get("attributes"); if (!at) continue;
            std::vector<float> P, N, T, C;
            if (!lerAcessor((int)at->numOr("POSITION", -1), 3, P) || P.empty()) continue;
            size_t nv = P.size() / 3;
            if (saida.pos.size() / 3 + nv > LIMITE_VERT) continue;
            bool temN = lerAcessor((int)at->numOr("NORMAL", -1), 3, N) && N.size() == nv * 3;
            bool temT = lerAcessor((int)at->numOr("TEXCOORD_0", -1), 2, T) && T.size() == nv * 2;
            // COR: COLOR_0 (VEC3 ou VEC4) x cor base do material
            int accC = (int)at->numOr("COLOR_0", -1);
            bool temC = false; int compC = 3;
            if (accC >= 0 && accC < (int)accs->arr.size()) {
                const JVal* tp = accs->arr[accC].get("type");
                compC = (tp && tp->str == "VEC4") ? 4 : 3;
                temC = lerAcessor(accC, compC, C) && C.size() == nv * compC;
            }
            float base[3] = {0.85f, 0.85f, 0.88f};
            int matId = (int)pr.numOr("material", -1);
            if (mats && mats->ehArr() && matId >= 0 && matId < (int)mats->arr.size()) {
                const JVal* pbr = mats->arr[matId].get("pbrMetallicRoughness");
                const JVal* f = pbr ? pbr->get("baseColorFactor") : nullptr;
                if (f && f->ehArr() && f->arr.size() >= 3) { for (int k = 0; k < 3; k++) base[k] = (float)f->arr[k].num; }
                else if (pbr) { base[0] = base[1] = base[2] = 1.0f; }
            }
            uint32_t off0 = (uint32_t)(saida.pos.size() / 3);
            for (size_t i = 0; i < nv; i++) {
                Vec3 p = mundo.transformPoint({P[i*3], P[i*3+1], P[i*3+2]});
                saida.pos.insert(saida.pos.end(), {p.x, p.y, p.z});
                if (temN) {
                    // normal = transposta da inversa (matriz de normais)
                    Vec3 n{inv.m[0]*N[i*3] + inv.m[1]*N[i*3+1] + inv.m[2]*N[i*3+2],
                           inv.m[4]*N[i*3] + inv.m[5]*N[i*3+1] + inv.m[6]*N[i*3+2],
                           inv.m[8]*N[i*3] + inv.m[9]*N[i*3+1] + inv.m[10]*N[i*3+2]};
                    n = n.normalized();
                    saida.norm.insert(saida.norm.end(), {n.x, n.y, n.z});
                } else saida.norm.insert(saida.norm.end(), {0, 1, 0});
                if (temT) saida.uv.insert(saida.uv.end(), {T[i*2], T[i*2+1]});
                else saida.uv.insert(saida.uv.end(), {0.0f, 0.0f});
                float cr = base[0], cg = base[1], cb = base[2];
                if (temC) { cr *= C[i*compC]; cg *= C[i*compC+1]; cb *= C[i*compC+2]; }
                saida.cor.insert(saida.cor.end(), {cr, cg, cb});
            }
            if (!temN) faltouNormal = true;
            std::vector<uint32_t> id;
            int accI = (int)pr.numOr("indices", -1);
            if (accI >= 0) { if (!lerIndices(accI, id)) id.clear(); }
            else { id.resize(nv); for (size_t i = 0; i < nv; i++) id[i] = (uint32_t)i; }
            std::vector<uint32_t> tris;
            if (modo == 4) tris = id;
            else if (modo == 5) {
                for (size_t i = 2; i < id.size(); i++) {
                    if (i % 2 == 0) tris.insert(tris.end(), {id[i-2], id[i-1], id[i]});
                    else tris.insert(tris.end(), {id[i-1], id[i-2], id[i]});
                }
            } else for (size_t i = 2; i < id.size(); i++) tris.insert(tris.end(), {id[0], id[i-1], id[i]});
            for (size_t t = 0; t + 2 < tris.size(); t += 3) {
                uint32_t a = tris[t], b = tris[t+1], c = tris[t+2];
                if (a >= nv || b >= nv || c >= nv) continue;
                if (det < 0) std::swap(b, c); // espelhamento inverte o sentido da face
                saida.idx.insert(saida.idx.end(), {off0 + a, off0 + b, off0 + c});
                trianguloTotal++;
            }
        }
    };

    // percorre a cena a partir dos nos raiz
    std::vector<int> raizes;
    if (nos && nos->ehArr() && !nos->arr.empty()) {
        const JVal* cenas = raiz.get("scenes");
        int cenaAtual = (int)raiz.numOr("scene", 0);
        if (cenas && cenas->ehArr() && cenaAtual >= 0 && cenaAtual < (int)cenas->arr.size()) {
            const JVal* ns = cenas->arr[cenaAtual].get("nodes");
            if (ns && ns->ehArr()) for (auto& n : ns->arr) raizes.push_back((int)n.num);
        }
        if (raizes.empty()) { // sem cena: nos que nao sao filhos de ninguem
            std::vector<char> filho(nos->arr.size(), 0);
            for (auto& n : nos->arr) {
                const JVal* ch = n.get("children");
                if (ch && ch->ehArr()) for (auto& c : ch->arr) { int k = (int)c.num; if (k >= 0 && k < (int)filho.size()) filho[k] = 1; }
            }
            for (int i = 0; i < (int)filho.size(); i++) if (!filho[i]) raizes.push_back(i);
        }
        int visitados = 0;
        std::function<void(int, const Mat4&, int)> visitar = [&](int id, const Mat4& pai, int prof) {
            if (id < 0 || id >= (int)nos->arr.size() || prof > 40 || ++visitados > 100000) return;
            const JVal& n = nos->arr[id];
            Mat4 local;
            const JVal* mt = n.get("matrix");
            if (mt && mt->ehArr() && mt->arr.size() == 16) { for (int k = 0; k < 16; k++) local.m[k] = (float)mt->arr[k].num; }
            else {
                Mat4 T, R, S;
                const JVal* t = n.get("translation"); const JVal* r = n.get("rotation"); const JVal* sc = n.get("scale");
                if (t && t->ehArr() && t->arr.size() == 3) { T.m[12] = (float)t->arr[0].num; T.m[13] = (float)t->arr[1].num; T.m[14] = (float)t->arr[2].num; }
                if (r && r->ehArr() && r->arr.size() == 4) R = matrizDeQuat((float)r->arr[0].num, (float)r->arr[1].num, (float)r->arr[2].num, (float)r->arr[3].num);
                if (sc && sc->ehArr() && sc->arr.size() == 3) { S.m[0] = (float)sc->arr[0].num; S.m[5] = (float)sc->arr[1].num; S.m[10] = (float)sc->arr[2].num; }
                local = Mat4::multiply(T, Mat4::multiply(R, S));
            }
            Mat4 mundo = Mat4::multiply(pai, local);
            if (n.get("mesh")) adicionarMalha((int)n.numOr("mesh", -1), mundo);
            const JVal* ch = n.get("children");
            if (ch && ch->ehArr()) for (auto& c : ch->arr) visitar((int)c.num, mundo, prof + 1);
        };
        for (int r : raizes) visitar(r, Mat4(), 0);
    }
    if (saida.idx.empty()) // sem nos utilizaveis: usa todas as malhas na origem
        for (int i = 0; i < (int)meshes->arr.size(); i++) adicionarMalha(i, Mat4());
    if (saida.idx.empty()) { erro = "GLB sem triangulos"; return false; }
    size_t nvTot = saida.pos.size() / 3;
    if (saida.uv.size() != nvTot * 2) saida.uv.assign(nvTot * 2, 0.0f);
    simplificar(saida);
    if (faltouNormal) recalcularNormais(saida);
    normalizarAsset(saida);
    (void)trianguloTotal;
    return true;
}

inline std::string extensaoMinuscula(const std::string& nome) {
    size_t p = nome.find_last_of('.');
    if (p == std::string::npos) return "";
    std::string e = nome.substr(p + 1);
    for (char& c : e) c = (char)tolower((unsigned char)c);
    return e;
}

inline bool importarAsset(const std::vector<uint8_t>& dados, const std::string& nomeArquivo,
                          CustomMesh& saida, std::string& erro) {
    std::string ext = extensaoMinuscula(nomeArquivo);
    std::string nome = nomeArquivo;
    size_t barra = nome.find_last_of("/\\");
    if (barra != std::string::npos) nome = nome.substr(barra + 1);
    size_t ponto = nome.find_last_of('.');
    if (ponto != std::string::npos) nome = nome.substr(0, ponto);
    if (ext == "obj") return importarObj(std::string(dados.begin(), dados.end()), nome, saida, erro);
    if (ext == "stl") return importarStl(dados, nome, saida, erro);
    if (ext == "glb") return importarGlb(dados, nome, saida, erro);
    erro = "Formato nao suportado: ." + ext + " (use OBJ, STL ou GLB)";
    return false;
}

} // namespace mf
