// MAPFORGE — importadores de assets 3D: OBJ, STL (ASCII/binário) e GLB básico.
// Lógica pura, testável no host.
#pragma once
#include "MapData.h"
#include <sstream>
#include <unordered_map>
#include <cmath>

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

// Limita triângulos para não travar o celular (amostragem simples)
inline void simplificar(CustomMesh& a, size_t maxTri = 60000) {
    size_t tri = a.idx.size() / 3;
    if (tri <= maxTri) return;
    size_t passo = (tri + maxTri - 1) / maxTri;
    std::vector<uint32_t> novo;
    for (size_t t = 0; t < tri; t += passo) {
        novo.push_back(a.idx[t*3]); novo.push_back(a.idx[t*3+1]); novo.push_back(a.idx[t*3+2]);
    }
    a.idx = std::move(novo);
}

inline bool importarObj(const std::string& texto, const std::string& nome, CustomMesh& saida, std::string& erro) {
    std::vector<Vec3> vs; std::vector<Vec2> vts; std::vector<Vec3> vns;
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
            Vec3 v; sscanf(linha.c_str() + 2, "%f %f %f", &v.x, &v.y, &v.z); vs.push_back(v);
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

// GLB básico: lê o JSON interno, buffers e a primeira malha (POSITION/NORMAL/UV/índices)
inline bool importarGlb(const std::vector<uint8_t>& dados, const std::string& nome, CustomMesh& saida, std::string& erro) {
    saida = CustomMesh(); saida.nome = nome;
    if (dados.size() < 20 || memcmp(dados.data(), "glTF", 4) != 0) { erro = "Arquivo nao e GLB"; return false; }
    uint32_t jsonLen; memcpy(&jsonLen, dados.data() + 12, 4);
    if (20 + jsonLen > dados.size()) { erro = "GLB truncado"; return false; }
    std::string json((const char*)dados.data() + 20, jsonLen);
    const uint8_t* bin = nullptr; size_t binLen = 0;
    size_t pos = 20 + jsonLen;
    if (pos + 8 <= dados.size()) {
        uint32_t blen; memcpy(&blen, dados.data() + pos, 4);
        if (memcmp(dados.data() + pos + 4, "BIN\0", 4) == 0) { bin = dados.data() + pos + 8; binLen = blen; }
    }
    if (!bin) { erro = "GLB sem buffer binario"; return false; }
    // Extração simples dos arrays do JSON (bufferViews/accessors/meshes)
    auto numerosApos = [&](const std::string& chave, size_t inicio) -> std::vector<double> {
        std::vector<double> r;
        size_t p = json.find(chave, inicio);
        if (p == std::string::npos) return r;
        p = json.find('[', p); if (p == std::string::npos) return r;
        size_t fim = json.find(']', p); if (fim == std::string::npos) return r;
        std::string trecho = json.substr(p, fim - p);
        // objetos dentro do array: extrai pares chave:numero em ordem
        size_t q = 0;
        while (true) {
            size_t dois = trecho.find(':', q); if (dois == std::string::npos) break;
            r.push_back(strtod(trecho.c_str() + dois + 1, nullptr));
            q = dois + 1;
        }
        return r;
    };
    // bufferViews: cada um tem buffer, byteOffset, byteLength (ordem pode variar; usamos busca por objeto)
    struct BV { size_t offset = 0, length = 0; };
    std::vector<BV> bvs;
    {
        size_t p = json.find("\"bufferViews\"");
        if (p != std::string::npos) {
            size_t ini = json.find('[', p), fim = json.find(']', ini);
            std::string trecho = json.substr(ini, fim - ini);
            size_t q = 0;
            while (true) {
                size_t a = trecho.find('{', q); if (a == std::string::npos) break;
                size_t b = trecho.find('}', a); if (b == std::string::npos) break;
                std::string obj = trecho.substr(a, b - a);
                BV bv;
                size_t po = obj.find("\"byteOffset\"");
                if (po != std::string::npos) bv.offset = (size_t)strtod(obj.c_str() + obj.find(':', po) + 1, nullptr);
                size_t pl = obj.find("\"byteLength\"");
                if (pl != std::string::npos) bv.length = (size_t)strtod(obj.c_str() + obj.find(':', pl) + 1, nullptr);
                bvs.push_back(bv);
                q = b + 1;
            }
        }
    }
    struct Acc { int bv = -1; size_t offset = 0; int compType = 0; int count = 0; std::string tipo; };
    std::vector<Acc> accs;
    {
        size_t p = json.find("\"accessors\"");
        if (p != std::string::npos) {
            size_t ini = json.find('[', p), fim = json.find(']', ini);
            std::string trecho = json.substr(ini, fim - ini);
            size_t q = 0;
            while (true) {
                size_t a = trecho.find('{', q); if (a == std::string::npos) break;
                size_t b = trecho.find('}', a); if (b == std::string::npos) break;
                std::string obj = trecho.substr(a, b - a);
                Acc ac;
                auto campo = [&](const char* k) -> double {
                    size_t pp = obj.find(k); if (pp == std::string::npos) return 0;
                    return strtod(obj.c_str() + obj.find(':', pp) + 1, nullptr);
                };
                ac.bv = (int)campo("\"bufferView\"");
                ac.offset = (size_t)campo("\"byteOffset\"");
                ac.compType = (int)campo("\"componentType\"");
                ac.count = (int)campo("\"count\"");
                size_t pt = obj.find("\"type\"");
                if (pt != std::string::npos) {
                    size_t q1 = obj.find('"', obj.find(':', pt) + 1);
                    size_t q2 = obj.find('"', q1 + 1);
                    ac.tipo = obj.substr(q1 + 1, q2 - q1 - 1);
                }
                accs.push_back(ac);
                q = b + 1;
            }
        }
    }
    // primeira primitiva: POSITION / NORMAL / TEXCOORD_0 / indices
    auto atributo = [&](const char* nomeAttr) -> int {
        size_t p = json.find(nomeAttr);
        if (p == std::string::npos) return -1;
        size_t dois = json.find(':', p);
        return (int)strtod(json.c_str() + dois + 1, nullptr);
    };
    int accPos = atributo("\"POSITION\"");
    int accNorm = atributo("\"NORMAL\"");
    int accUv = atributo("\"TEXCOORD_0\"");
    int accIdx = atributo("\"indices\"");
    if (accPos < 0 || accPos >= (int)accs.size()) { erro = "GLB sem POSITION"; return false; }
    auto lerFloats = [&](int accId, int comps) -> std::vector<float> {
        std::vector<float> r;
        if (accId < 0 || accId >= (int)accs.size()) return r;
        const Acc& ac = accs[accId];
        if (ac.bv < 0 || ac.bv >= (int)bvs.size()) return r;
        size_t base = bvs[ac.bv].offset + ac.offset;
        size_t total = (size_t)ac.count * comps;
        if (base + total * 4 > binLen) return r;
        r.resize(total);
        memcpy(r.data(), bin + base, total * 4);
        return r;
    };
    saida.pos = lerFloats(accPos, 3);
    saida.norm = lerFloats(accNorm, 3);
    saida.uv = lerFloats(accUv, 2);
    if (saida.pos.empty()) { erro = "GLB: vertices vazios"; return false; }
    if (accIdx >= 0 && accIdx < (int)accs.size()) {
        const Acc& ac = accs[accIdx];
        if (ac.bv >= 0 && ac.bv < (int)bvs.size()) {
            size_t base = bvs[ac.bv].offset + ac.offset;
            saida.idx.resize(ac.count);
            if (ac.compType == 5125) { // uint32
                if (base + (size_t)ac.count * 4 <= binLen) memcpy(saida.idx.data(), bin + base, ac.count * 4);
            } else if (ac.compType == 5123) { // uint16
                for (int i = 0; i < ac.count; i++) {
                    uint16_t v; memcpy(&v, bin + base + i * 2, 2); saida.idx[i] = v;
                }
            } else if (ac.compType == 5121) { // uint8
                for (int i = 0; i < ac.count; i++) saida.idx[i] = bin[base + i];
            }
        }
    }
    if (saida.idx.empty()) { // sem índices: triângulos sequenciais
        for (uint32_t i = 0; i < saida.pos.size() / 3; i++) saida.idx.push_back(i);
    }
    simplificar(saida);
    if (saida.norm.size() != saida.pos.size()) recalcularNormais(saida);
    if (saida.uv.size() != saida.pos.size() / 3 * 2) saida.uv.assign(saida.pos.size() / 3 * 2, 0.0f);
    normalizarAsset(saida);
    (void)numerosApos;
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
