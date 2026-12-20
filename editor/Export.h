// MAPFORGE — exportadores: script Lua para Roblox Studio/Rustudio, GLB, OBJ e PNG.
// Lógica pura (sem OpenGL), testável no host.
#pragma once
#include "MapData.h"
#include "Terrain.h"
#include "Objects.h"
#include <sstream>
#include <cmath>
#include <map>
#include <set>

namespace mf {

inline std::string luaEscape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '"' || c == '\\') { r += '\\'; r += c; }
        else if (c == '\n') r += "\\n";
        else if ((unsigned char)c < 0x20) r += ' ';
        else r += c;
    }
    return r;
}

// PNG mínimo (RGBA, deflate armazenado) para a foto do mapa
inline uint32_t crc32png(const uint8_t* dados, size_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        crc ^= dados[i];
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int)(crc & 1)));
    }
    return crc ^ 0xFFFFFFFFu;
}
inline std::vector<uint8_t> codificarPng(const uint8_t* rgba, int w, int h) {
    std::vector<uint8_t> out = {137,80,78,71,13,10,26,10};
    auto chunk = [&](const char* tipo, const std::vector<uint8_t>& dados) {
        uint32_t len = (uint32_t)dados.size();
        out.insert(out.end(), {(uint8_t)(len>>24),(uint8_t)(len>>16),(uint8_t)(len>>8),(uint8_t)len});
        size_t ini = out.size();
        out.insert(out.end(), tipo, tipo + 4);
        out.insert(out.end(), dados.begin(), dados.end());
        uint32_t crc = crc32png(out.data() + ini, 4 + dados.size());
        out.insert(out.end(), {(uint8_t)(crc>>24),(uint8_t)(crc>>16),(uint8_t)(crc>>8),(uint8_t)crc});
    };
    std::vector<uint8_t> ihdr = {(uint8_t)(w>>24),(uint8_t)(w>>16),(uint8_t)(w>>8),(uint8_t)w,
                                 (uint8_t)(h>>24),(uint8_t)(h>>16),(uint8_t)(h>>8),(uint8_t)h,
                                 8, 6, 0, 0, 0};
    chunk("IHDR", ihdr);
    // zlib com blocos armazenados
    std::vector<uint8_t> idat = {0x78, 0x01};
    std::vector<uint8_t> bruto;
    bruto.reserve((w * 4 + 1) * h);
    for (int j = 0; j < h; j++) {
        bruto.push_back(0); // filtro none
        bruto.insert(bruto.end(), rgba + (size_t)j * w * 4, rgba + (size_t)(j + 1) * w * 4);
    }
    size_t pos = 0;
    while (pos < bruto.size()) {
        size_t bloco = std::min<size_t>(65535, bruto.size() - pos);
        bool ultimo = (pos + bloco == bruto.size());
        idat.push_back(ultimo ? 1 : 0);
        idat.push_back((uint8_t)bloco); idat.push_back((uint8_t)(bloco >> 8));
        uint16_t nlen = (uint16_t)~(uint16_t)bloco;
        idat.push_back((uint8_t)nlen); idat.push_back((uint8_t)(nlen >> 8));
        idat.insert(idat.end(), bruto.begin() + pos, bruto.begin() + pos + bloco);
        pos += bloco;
    }
    uint32_t adler = 1;
    for (uint8_t b : bruto) {
        uint32_t a = (adler & 0xFFFF) + b; if (a >= 65521) a -= 65521;
        uint32_t bb = ((adler >> 16) + a) % 65521;
        adler = (bb << 16) | a;
    }
    idat.insert(idat.end(), {(uint8_t)(adler>>24),(uint8_t)(adler>>16),(uint8_t)(adler>>8),(uint8_t)adler});
    chunk("IDAT", idat);
    chunk("IEND", {});
    return out;
}

// ---------- classificacao de material por cor (para o terreno do Roblox) ----------
inline Color corMediaMaterial(const MaterialDef& m) { return mixColor(m.cor, m.cor2, 0.3f); }
inline int indiceMaterialPorCor(uint8_t r, uint8_t g, uint8_t b) {
    const auto& l = materiais();
    int melhor = 0; float melhorD = 1e9f;
    for (int i = 0; i < (int)l.size(); i++) {
        Color c = corMediaMaterial(l[i]);
        float dr = r / 255.0f - c.r, dg = g / 255.0f - c.g, db = b / 255.0f - c.b;
        float d = dr * dr * 1.0f + dg * dg * 1.2f + db * db * 0.9f;
        if (d < melhorD) { melhorD = d; melhor = i; }
    }
    return melhor;
}
// Material do Roblox Terrain equivalente (nem todo Enum.Material vale para Terrain)
inline const char* materialTerrenoRoblox(const std::string& id) {
    static const std::map<std::string, const char*> tabela = {
        {"grama", "Grass"}, {"grama_seca", "LeafyGrass"}, {"floresta", "LeafyGrass"}, {"areia", "Sand"},
        {"areia_molhada", "Sand"}, {"terra", "Ground"}, {"lama", "Mud"}, {"pedra", "Rock"},
        {"rocha", "Slate"}, {"neve", "Snow"}, {"gelo", "Glacier"}, {"concreto", "Concrete"},
        {"asfalto", "Asphalt"}, {"tijolo", "Brick"}, {"madeira", "WoodPlanks"}, {"metal", "Slate"},
        {"cascalho", "Cobblestone"}, {"telha", "Brick"}, {"lava", "CrackedLava"}, {"agua_rasa", "Water"},
        {"cristal", "Ice"}, {"neon", "Salt"}};
    auto it = tabela.find(id);
    return it != tabela.end() ? it->second : "Grass";
}

// ---------- modelos do Roblox: cada objeto da biblioteca vira varias Parts ----------
struct ParteRb {
    int forma;               // 0 bloco, 1 cilindro (eixo Y), 2 esfera
    float cx, cy, cz;        // centro local (origem na base do objeto)
    float sx, sy, sz;        // bloco: tamanho; cilindro: sx=sz=diametro, sy=altura; esfera: diametro
    float rx, ry, rz;        // rotacao local em graus (aplicada Y, X, Z)
    Color cor;
};
inline void rbCone(std::vector<ParteRb>& p, float cx, float cy, float cz, float raio, float alt, Color c, int camadas = 4) {
    for (int i = 0; i < camadas; i++) {
        float r = raio * (1.0f - (i + 0.5f) / camadas);
        float h = alt / camadas;
        p.push_back({1, cx, cy - alt / 2 + (i + 0.5f) * h, cz, r * 2, h, r * 2, 0, 0, 0, c});
    }
}
inline std::vector<ParteRb> partesRoblox(const std::string& tipo) {
    std::vector<ParteRb> p;
    auto B = [&](float cx, float cy, float cz, float sx, float sy, float sz, Color c, float rx = 0, float ry = 0, float rz = 0) {
        p.push_back({0, cx, cy, cz, sx, sy, sz, rx, ry, rz, c}); };
    auto C = [&](float cx, float cy, float cz, float raio, float alt, Color c) {
        p.push_back({1, cx, cy, cz, raio * 2, alt, raio * 2, 0, 0, 0, c}); };
    auto E = [&](float cx, float cy, float cz, float raio, Color c) {
        p.push_back({2, cx, cy, cz, raio * 2, raio * 2, raio * 2, 0, 0, 0, c}); };
    if (tipo == "arvore") {
        C(0, 1.6f, 0, 0.42f, 3.2f, corHex(101, 67, 33));
        E(0, 4.6f, 0, 2.0f, corHex(46, 125, 50)); E(1.1f, 3.8f, 0.5f, 1.3f, corHex(56, 142, 60)); E(-1.1f, 3.9f, -0.4f, 1.2f, corHex(39, 110, 44));
    } else if (tipo == "palmeira") {
        for (int i = 0; i < 5; i++) C(i * 0.32f, 0.9f + i * 1.35f, 0, 0.34f - i * 0.03f, 1.5f, corHex(141, 110, 72));
        float tx = 1.6f, ty = 7.6f;
        for (int i = 0; i < 7; i++) {
            float a = i * 6.2831853f / 7;
            B(tx + std::cos(a) * 1.5f, ty - 0.45f, std::sin(a) * 1.5f, 3.2f, 0.14f, 0.8f, corHex(46, 160, 67), 0, -a * 57.29578f, 0);
        }
        E(tx, ty - 0.45f, 0, 0.42f, corHex(121, 85, 45));
    } else if (tipo == "pinheiro") {
        C(0, 1.0f, 0, 0.4f, 2.0f, corHex(90, 60, 35));
        rbCone(p, 0, 3.4f, 0, 2.3f, 3.6f, corHex(27, 94, 52)); rbCone(p, 0, 5.6f, 0, 1.7f, 3.2f, corHex(33, 112, 62)); rbCone(p, 0, 7.6f, 0, 1.1f, 2.8f, corHex(40, 130, 72));
    } else if (tipo == "pedra") {
        E(0, 1.1f, 0, 1.7f, corHex(128, 130, 136)); E(1.3f, 0.7f, 0.7f, 1.0f, corHex(110, 112, 118));
    } else if (tipo == "montanha") {
        rbCone(p, 0, 6.0f, 0, 8.0f, 12.0f, corHex(105, 100, 105), 7); rbCone(p, 0, 10.6f, 0, 2.6f, 3.4f, corHex(240, 244, 250), 3);
        rbCone(p, 5.5f, 3.4f, 3.0f, 4.5f, 6.8f, corHex(95, 92, 98), 4);
    } else if (tipo == "cristal") {
        rbCone(p, 0, 2.2f, 0, 1.0f, 4.4f, corHex(150, 95, 235), 3); rbCone(p, 1.2f, 1.3f, 0.6f, 0.6f, 2.6f, corHex(120, 70, 210), 3);
        rbCone(p, -1.1f, 1.0f, -0.5f, 0.5f, 2.0f, corHex(170, 120, 245), 3);
    } else if (tipo == "casa") {
        B(0, 2.6f, 0, 10, 5.2f, 9, corHex(232, 222, 200));
        float ang = std::atan2(3.0f, 5.1f) * 57.29578f, comp = std::sqrt(5.1f * 5.1f + 9.0f) + 0.3f;
        B(0, 6.7f, 2.55f, 11.2f, 0.3f, comp, corHex(165, 70, 50), ang, 0, 0);
        B(0, 6.7f, -2.55f, 11.2f, 0.3f, comp, corHex(150, 62, 44), -ang, 0, 0);
        B(0, 1.7f, 4.56f, 1.8f, 3.4f, 0.15f, corHex(110, 72, 40));
        B(-3.0f, 3.1f, 4.56f, 1.8f, 1.8f, 0.15f, corHex(140, 200, 235)); B(3.0f, 3.1f, 4.56f, 1.8f, 1.8f, 0.15f, corHex(140, 200, 235));
        B(3.4f, 7.6f, -2.0f, 1.1f, 2.6f, 1.1f, corHex(150, 90, 80));
    } else if (tipo == "parede") {
        B(0, 2.5f, 0, 8, 5, 1, corHex(190, 185, 178)); B(0, 5.25f, 0, 8.4f, 0.5f, 1.3f, corHex(160, 155, 148));
    } else if (tipo == "rampa") {
        float ang = std::atan2(3.0f, 8.0f) * 57.29578f, comp = std::sqrt(64.0f + 9.0f);
        B(0, 1.5f, 0, 5, 0.5f, comp, corHex(170, 168, 165), ang, 0, 0);
    } else if (tipo == "caixa") {
        B(0, 1.5f, 0, 3, 3, 3, corHex(176, 132, 80));
    } else if (tipo == "cerca") {
        for (int i = 0; i < 5; i++) B(-2.7f + i * 1.35f, 1.2f, 0, 0.34f, 2.4f, 0.34f, corHex(150, 112, 70));
        B(0, 1.75f, 0, 6.2f, 0.4f, 0.22f, corHex(165, 125, 80)); B(0, 0.75f, 0, 6.2f, 0.4f, 0.22f, corHex(165, 125, 80));
    } else if (tipo == "torre") {
        C(0, 6.0f, 0, 2.8f, 12.0f, corHex(168, 164, 158)); C(0, 12.6f, 0, 3.5f, 1.2f, corHex(140, 136, 130));
        rbCone(p, 0, 15.4f, 0, 3.9f, 4.6f, corHex(90, 110, 170)); B(0, 2.0f, 2.95f, 1.7f, 4.0f, 0.2f, corHex(90, 60, 38)); B(0, 9.5f, 2.72f, 1.3f, 1.9f, 0.2f, corHex(255, 214, 120));
    } else if (tipo == "ponte") {
        B(0, 0.5f, 0, 14, 1.0f, 4, corHex(150, 112, 70));
        for (int i = 0; i < 6; i++) { float x = -6.2f + i * 2.5f; B(x, 1.6f, 1.85f, 0.32f, 1.4f, 0.32f, corHex(130, 96, 58)); B(x, 1.6f, -1.85f, 0.32f, 1.4f, 0.32f, corHex(130, 96, 58)); }
        B(0, 2.35f, 1.85f, 14, 0.3f, 0.3f, corHex(165, 125, 80)); B(0, 2.35f, -1.85f, 14, 0.3f, 0.3f, corHex(165, 125, 80));
        B(-4.5f, -1.6f, 0, 1.2f, 3.4f, 3.4f, corHex(120, 118, 115)); B(4.5f, -1.6f, 0, 1.2f, 3.4f, 3.4f, corHex(120, 118, 115));
    } else if (tipo == "barril") {
        C(0, 1.4f, 0, 1.05f, 2.8f, corHex(150, 104, 60)); C(0, 0.7f, 0, 1.12f, 0.28f, corHex(80, 82, 88)); C(0, 2.1f, 0, 1.12f, 0.28f, corHex(80, 82, 88));
    } else if (tipo == "poste") {
        C(0, 3.4f, 0, 0.22f, 6.8f, corHex(70, 72, 78)); B(0.9f, 6.7f, 0, 2.0f, 0.24f, 0.24f, corHex(70, 72, 78)); B(1.8f, 6.45f, 0, 0.8f, 0.3f, 0.55f, corHex(255, 226, 150));
    } else { // part / bloco
        B(0, 1.5f, 0, 3, 3, 3, corHex(200, 202, 206));
    }
    return p;
}

// Gera o script Lua que recria o mapa no Roblox Studio/Rustudio:
//  - Terreno REAL do Roblox (workspace.Terrain:FillBlock) com materiais pela pintura e agua;
//  - Objetos da biblioteca como Models de varias Parts (arvores, casas, torres...);
//  - Assets importados e texturas de imagem viram marcadores com aviso.
inline std::string exportarLua(const MapData& m) {
    Terrain terr; terr.mapa = const_cast<MapData*>(&m);
    std::ostringstream s;
    char buf[640];
    std::string nomeMapa = luaEscape(m.nome);
    s << "-- MAPFORGE - mapa \"" << nomeMapa << "\" exportado para Roblox Studio/Rustudio\n"
      << "-- Cole no Command Bar (View > Command Bar) ou num Script e execute UMA vez.\n"
      << "-- Terreno = Terrain de verdade (materiais pela pintura + agua). Objetos = Models.\n"
      << "-- Assets importados e texturas de imagem viram marcadores: coloque o modelo/imagem no lugar.\n\n"
      << "local Lighting = game:GetService(\"Lighting\")\n"
      << "local mapa = workspace:FindFirstChild(\"MAPFORGE_" << nomeMapa << "\")\n"
      << "if mapa then mapa:Destroy() end\n"
      << "mapa = Instance.new(\"Folder\")\n"
      << "mapa.Name = \"MAPFORGE_" << nomeMapa << "\"\n"
      << "mapa.Parent = workspace\n\n";
    // Ambiente / Lighting
    snprintf(buf, sizeof buf, "Lighting.ClockTime = %.2f\n", m.ambiente.hora); s << buf;
    float fogEnd = lerpf(900.0f, 140.0f, clampf(m.ambiente.nevoa, 0, 1));
    snprintf(buf, sizeof buf, "Lighting.FogEnd = %.0f\nLighting.FogStart = %.0f\n", fogEnd, fogEnd * 0.35f); s << buf;
    s << "Lighting.Brightness = " << (m.ambiente.brilho * 2.0f) << "\n";
    s << "Lighting.GlobalShadows = " << (m.ambiente.sombras ? "true" : "false") << "\n";
    if (m.ambiente.clima == "noite") s << "Lighting.Ambient = Color3.fromRGB(40, 45, 70)\n";
    else if (m.ambiente.clima == "por_do_sol") s << "Lighting.Ambient = Color3.fromRGB(120, 85, 70)\n";
    else if (m.ambiente.clima == "vulcao") s << "Lighting.Ambient = Color3.fromRGB(90, 45, 40)\n";
    else s << "Lighting.Ambient = Color3.fromRGB(110, 115, 125)\n";
    s << "local atmosfera = Lighting:FindFirstChildOfClass(\"Atmosphere\") or Instance.new(\"Atmosphere\", Lighting)\n"
      << "atmosfera.Density = " << (0.15f + m.ambiente.nevoa * 0.45f) << "\n\n";

    // ---- Terreno real: colunas de 4 studs (voxel do Roblox) ----
    const float CEL = 4.0f;
    int cols = std::max(4, std::min(128, (int)std::ceil(m.terrenoTamanho / CEL)));
    float cel = m.terrenoTamanho / cols;
    float minH = 1e9f;
    std::vector<float> topo((size_t)cols * cols);
    std::vector<int> matCol((size_t)cols * cols);
    std::vector<std::string> nomesTerreno; std::map<std::string, int> idxNome;
    int pn = m.pinturaN;
    auto corPintura = [&](float x, float z, uint8_t* rgb) {
        int pi = (int)clampf((x + m.terrenoTamanho / 2) / m.terrenoTamanho * (pn - 1), 0, (float)(pn - 1));
        int pj = (int)clampf((z + m.terrenoTamanho / 2) / m.terrenoTamanho * (pn - 1), 0, (float)(pn - 1));
        const uint8_t* px = &m.pintura[((size_t)pj * pn + pi) * 4];
        rgb[0] = px[0]; rgb[1] = px[1]; rgb[2] = px[2];
    };
    for (int j = 0; j < cols; j++)
        for (int i = 0; i < cols; i++) {
            float x0 = -m.terrenoTamanho / 2 + i * cel, z0 = -m.terrenoTamanho / 2 + j * cel;
            float soma = 0; int votos[64] = {0};
            for (int b = 0; b < 3; b++)
                for (int a = 0; a < 3; a++) {
                    float x = x0 + (a + 0.5f) / 3 * cel, z = z0 + (b + 0.5f) / 3 * cel;
                    soma += terr.alturaEm(x, z);
                    uint8_t rgb[3]; corPintura(x, z, rgb);
                    votos[indiceMaterialPorCor(rgb[0], rgb[1], rgb[2]) % 64]++;
                }
            int vencedor = 0;
            for (int k = 1; k < 64; k++) if (votos[k] > votos[vencedor]) vencedor = k;
            std::string nomeRb = materialTerrenoRoblox(materiais()[vencedor].id);
            if (!idxNome.count(nomeRb)) { idxNome[nomeRb] = (int)nomesTerreno.size() + 1; nomesTerreno.push_back(nomeRb); }
            float h = soma / 9.0f;
            topo[(size_t)j * cols + i] = h; minH = std::min(minH, h);
            matCol[(size_t)j * cols + i] = idxNome[nomeRb];
        }
    float fundo = std::floor(minH) - 8.0f;
    s << "-- Terreno (Terrain real do Roblox)\n"
      << "local terreno = workspace.Terrain\n"
      << "terreno:Clear()\n"
      << "local N, CEL, ORIGEM, FUNDO, AGUA = " << cols << ", " << cel << ", " << (-m.terrenoTamanho / 2)
      << ", " << fundo << ", " << m.ambiente.nivelAgua << "\n"
      << "local NOMES = {";
    for (size_t i = 0; i < nomesTerreno.size(); i++) s << (i ? ", " : "") << "\"" << nomesTerreno[i] << "\"";
    s << "}\nlocal ALTURAS = {";
    for (size_t i = 0; i < topo.size(); i++) { snprintf(buf, sizeof buf, "%s%.1f", i ? "," : "", topo[i]); s << buf; if (i % 32 == 31) s << "\n"; }
    s << "}\nlocal MATERIAIS = {";
    for (size_t i = 0; i < matCol.size(); i++) { s << (i ? "," : "") << matCol[i]; if (i % 64 == 63) s << "\n"; }
    s << "}\n"
      << "for j = 0, N - 1 do\n"
      << "    for i = 0, N - 1 do\n"
      << "        local k = j * N + i + 1\n"
      << "        local x, z = ORIGEM + i * CEL + CEL / 2, ORIGEM + j * CEL + CEL / 2\n"
      << "        local topo = ALTURAS[k]\n"
      << "        local mat = Enum.Material[NOMES[MATERIAIS[k]]]\n"
      << "        terreno:FillBlock(CFrame.new(x, FUNDO + (topo - FUNDO) / 2, z), Vector3.new(CEL, topo - FUNDO, CEL), mat)\n"
      << "        if AGUA > topo + 0.5 then\n"
      << "            terreno:FillBlock(CFrame.new(x, (topo + AGUA) / 2, z), Vector3.new(CEL, AGUA - topo, CEL), Enum.Material.Water)\n"
      << "        end\n"
      << "    end\n"
      << "end\n\n";

    // ---- Modelos (uma tabela por tipo usado + construtor generico) ----
    std::set<std::string> usados;
    for (const auto& o : m.objetos)
        if (o.tipo != "spawn" && o.tipo != "luz" && o.tipo != "asset") usados.insert(o.tipo);
    s << "-- Modelos da biblioteca: {forma(0 bloco,1 cilindro,2 esfera), cx,cy,cz, sx,sy,sz, rx,ry,rz, r,g,b}\n"
      << "local MODELOS = {}\n";
    for (const auto& tipo : usados) {
        s << "MODELOS[\"" << luaEscape(tipo) << "\"] = {";
        for (const auto& pt : partesRoblox(tipo)) {
            snprintf(buf, sizeof buf, "{%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,%.1f,%.1f,%d,%d,%d},", pt.forma, pt.cx, pt.cy, pt.cz,
                     pt.sx, pt.sy, pt.sz, pt.rx, pt.ry, pt.rz, (int)(pt.cor.r * 255), (int)(pt.cor.g * 255), (int)(pt.cor.b * 255));
            s << buf;
        }
        s << "}\n";
    }
    s << "\nlocal function modelo(nome, tipo, pos, rotY, esc, cor, material)\n"
      << "    local m = Instance.new(\"Model\")\n"
      << "    m.Name = nome\n"
      << "    local base = CFrame.new(pos) * CFrame.Angles(0, math.rad(rotY), 0)\n"
      << "    for _, d in ipairs(MODELOS[tipo]) do\n"
      << "        local p = Instance.new(\"Part\")\n"
      << "        p.Anchored = true\n"
      << "        p.TopSurface = Enum.SurfaceType.Smooth\n"
      << "        p.BottomSurface = Enum.SurfaceType.Smooth\n"
      << "        p.Color = cor or Color3.fromRGB(d[11], d[12], d[13])\n"
      << "        p.Material = material or Enum.Material.SmoothPlastic\n"
      << "        local local_cf = CFrame.new(d[2] * esc.X, d[3] * esc.Y, d[4] * esc.Z)\n"
      << "            * CFrame.Angles(0, math.rad(d[9]), 0) * CFrame.Angles(math.rad(d[8]), 0, 0) * CFrame.Angles(0, 0, math.rad(d[10]))\n"
      << "        if d[1] == 1 then\n"
      << "            p.Shape = Enum.PartType.Cylinder\n"
      << "            p.Size = Vector3.new(math.max(d[6] * esc.Y, 0.05), math.max(d[5] * esc.X, 0.05), math.max(d[7] * esc.Z, 0.05))\n"
      << "            local_cf = local_cf * CFrame.Angles(0, 0, math.rad(90))\n"
      << "        elseif d[1] == 2 then\n"
      << "            p.Shape = Enum.PartType.Ball\n"
      << "            p.Size = Vector3.new(d[5] * esc.X, d[6] * esc.Y, d[7] * esc.Z)\n"
      << "        else\n"
      << "            p.Size = Vector3.new(math.max(d[5] * esc.X, 0.05), math.max(d[6] * esc.Y, 0.05), math.max(d[7] * esc.Z, 0.05))\n"
      << "        end\n"
      << "        p.CFrame = base * local_cf\n"
      << "        p.Parent = m\n"
      << "    end\n"
      << "    m.Parent = mapa\n"
      << "    return m\n"
      << "end\n\n"
      << "local function parteSimples(nome, tamanho, posicao, rotacaoY, cor, material)\n"
      << "    local p = Instance.new(\"Part\")\n"
      << "    p.Name = nome\n    p.Size = tamanho\n"
      << "    p.CFrame = CFrame.new(posicao) * CFrame.Angles(0, math.rad(rotacaoY or 0), 0)\n"
      << "    p.Color = cor\n    p.Material = material or Enum.Material.SmoothPlastic\n    p.Anchored = true\n"
      << "    p.Parent = mapa\n    return p\nend\n\n";

    // ---- Objetos ----
    s << "-- Objetos\n";
    for (const auto& o : m.objetos) {
        float yBase = o.apoiar ? terr.alturaEm(o.pos.x, o.pos.z) : 0.0f;
        float y = yBase + o.pos.y;
        bool corCustom = o.usarCor;
        Color cor = o.cor;
        std::string material;
        if (!o.textura.empty() && o.textura.rfind("img:", 0) != 0) {
            int mi = indiceMaterial(o.textura);
            material = std::string("Enum.Material.") + materiais()[mi].roblox;
            if (!corCustom) { cor = materiais()[mi].cor; corCustom = true; }
        }
        std::string corLua = corCustom ? ("Color3.fromRGB(" + std::to_string((int)(clampf(cor.r,0,1)*255)) + ", " +
                             std::to_string((int)(clampf(cor.g,0,1)*255)) + ", " + std::to_string((int)(clampf(cor.b,0,1)*255)) + ")") : "nil";
        std::string matLua = material.empty() ? "nil" : material;
        std::string nome = luaEscape(o.nome);
        if (o.tipo == "spawn") {
            snprintf(buf, sizeof buf,
                "local spawn = Instance.new(\"SpawnLocation\")\n"
                "spawn.Name = \"%s\"\nspawn.Size = Vector3.new(6, 1, 6)\n"
                "spawn.CFrame = CFrame.new(%.2f, %.2f, %.2f) * CFrame.Angles(0, math.rad(%.1f), 0)\n"
                "spawn.Anchored = true\nspawn.Neutral = true\nspawn.Parent = mapa\n",
                nome.c_str(), o.pos.x, y + 0.5f, o.pos.z, o.rot.y);
            s << buf;
        } else if (o.tipo == "luz") {
            snprintf(buf, sizeof buf,
                "do local lp = parteSimples(\"%s\", Vector3.new(1, 1, 1), Vector3.new(%.2f, %.2f, %.2f), 0, "
                "Color3.fromRGB(255, 230, 170), Enum.Material.Neon)\n"
                "local luz = Instance.new(\"PointLight\", lp)\nluz.Range = %.1f\nluz.Brightness = 2 end\n",
                nome.c_str(), o.pos.x, y + 3.0f * o.escala.y, o.pos.z, 18.0f * o.escala.x);
            s << buf;
        } else if (o.tipo == "asset") {
            std::string nomeAsset = (o.asset >= 0 && o.asset < (int)m.assets.size()) ? m.assets[o.asset].nome : std::string("asset");
            snprintf(buf, sizeof buf,
                "-- MARCADOR DE ASSET: insira aqui o modelo \"%s\" (importado no MAPFORGE)\n"
                "do local mk = parteSimples(\"MARCADOR_%s\", Vector3.new(%.2f, %.2f, %.2f), Vector3.new(%.2f, %.2f, %.2f), %.1f, "
                "Color3.fromRGB(255, 170, 0), Enum.Material.Neon)\nmk.Transparency = 0.5\nmk.CanCollide = false end\n",
                luaEscape(nomeAsset).c_str(), nome.c_str(), 4.0f * o.escala.x, 4.0f * o.escala.y, 4.0f * o.escala.z,
                o.pos.x, y + 2.0f * o.escala.y, o.pos.z, o.rot.y);
            s << buf;
        } else {
            snprintf(buf, sizeof buf, "modelo(\"%s\", \"%s\", Vector3.new(%.2f, %.2f, %.2f), %.1f, Vector3.new(%.3f, %.3f, %.3f), %s, %s)\n",
                     nome.c_str(), luaEscape(o.tipo).c_str(), o.pos.x, y, o.pos.z, o.rot.y,
                     o.escala.x, o.escala.y, o.escala.z, corLua.c_str(), matLua.c_str());
            s << buf;
            if (!o.textura.empty() && o.textura.rfind("img:", 0) == 0)
                s << "-- AVISO: \"" << nome << "\" usa textura de imagem \"" << luaEscape(o.textura.substr(4))
                  << "\"; suba a imagem no Roblox e aplique como Texture/Decal.\n";
        }
    }
    s << "\nprint(\"MAPFORGE: mapa " << nomeMapa << " recriado com \" .. #mapa:GetDescendants() .. \" instancias\")\n";
    return s.str();
}

// ---------- GLB / OBJ: cena inteira para Blender, Unity, Godot, Roblox (importador 3D) ----------
struct MatrizesObjeto { Mat4 mundo; Mat4 invT; };
inline Mat4 matrizDoObjeto(const MapData& m, const Terrain& terr, const MapObject& o) {
    float y = (o.apoiar ? terr.alturaEm(o.pos.x, o.pos.z) : 0.0f) + o.pos.y;
    return Mat4::compose({o.pos.x, y, o.pos.z}, o.rot, o.escala);
}
// Geometria (local) de um objeto do mapa: biblioteca ou asset importado
struct GeoLocal { std::vector<float> pos, nor, uv, cor; std::vector<uint32_t> idx; };
inline GeoLocal geometriaDoObjeto(const MapData& m, const MapObject& o) {
    GeoLocal g;
    if (o.tipo == "asset" && o.asset >= 0 && o.asset < (int)m.assets.size()) {
        const auto& a = m.assets[o.asset];
        size_t nv = a.pos.size() / 3;
        g.pos = a.pos; g.nor = a.norm; g.uv = a.uv; g.idx = a.idx;
        if (g.nor.size() != nv * 3) g.nor.assign(nv * 3, 0.0f);
        if (g.uv.size() != nv * 2) g.uv.assign(nv * 2, 0.0f);
        if (a.cor.size() == nv * 3) g.cor = a.cor; else g.cor.assign(nv * 3, 0.85f);
        return g;
    }
    MeshData md = construirObjeto(o.tipo);
    for (const auto& v : md.vertices) {
        g.pos.insert(g.pos.end(), {v.x, v.y, v.z}); g.nor.insert(g.nor.end(), {v.nx, v.ny, v.nz});
        g.uv.insert(g.uv.end(), {v.u, v.v}); g.cor.insert(g.cor.end(), {v.r, v.g, v.b});
    }
    g.idx = md.indices;
    return g;
}
// Cor/material efetivo do objeto (tint do usuario ou cor do material de textura)
inline Color corBaseObjeto(const MapObject& o) {
    if (o.usarCor) return o.cor;
    if (!o.textura.empty() && o.textura.rfind("img:", 0) != 0) return materiais()[indiceMaterial(o.textura)].cor;
    return {1, 1, 1, 1};
}

// Malha do terreno (posicao, normal, uv) a partir do heightmap
inline GeoLocal geometriaTerreno(const MapData& m) {
    GeoLocal g; Terrain terr; terr.mapa = const_cast<MapData*>(&m);
    int n = m.terrenoN; float T = m.terrenoTamanho;
    g.pos.reserve((size_t)n * n * 3);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            float x = -T / 2 + i * terr.passo(), z = -T / 2 + j * terr.passo();
            Vec3 nr = terr.normalGrade(i, j);
            g.pos.insert(g.pos.end(), {x, m.alturas[(size_t)j * n + i], z});
            g.nor.insert(g.nor.end(), {nr.x, nr.y, nr.z});
            g.uv.insert(g.uv.end(), {(x + T / 2) / T, (z + T / 2) / T});
        }
    for (int j = 0; j < n - 1; j++)
        for (int i = 0; i < n - 1; i++) {
            uint32_t a = j * n + i, b = a + 1, c = a + n, d = c + 1;
            g.idx.insert(g.idx.end(), {a, c, b, b, c, d});
        }
    return g;
}

inline std::vector<uint8_t> exportarGlb(const MapData& m) {
    Terrain terr; terr.mapa = const_cast<MapData*>(&m);
    std::vector<uint8_t> bin;
    std::vector<std::string> views, accessors, meshesJ, nodesJ, materiaisJ;
    char buf[1024];
    auto alinhar = [&]() { while (bin.size() % 4) bin.push_back(0); };
    auto addView = [&](const void* d, size_t bytes, int alvo) {
        alinhar();
        size_t off = bin.size();
        bin.insert(bin.end(), (const uint8_t*)d, (const uint8_t*)d + bytes);
        if (alvo) snprintf(buf, sizeof buf, "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"target\":%d}", off, bytes, alvo);
        else snprintf(buf, sizeof buf, "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", off, bytes);
        views.push_back(buf);
        return (int)views.size() - 1;
    };
    auto addAcc = [&](int view, int comp, size_t count, const char* tipo, const std::string& extra = "") {
        snprintf(buf, sizeof buf, "{\"bufferView\":%d,\"componentType\":%d,\"count\":%zu,\"type\":\"%s\"%s}", view, comp, count, tipo, extra.c_str());
        accessors.push_back(buf);
        return (int)accessors.size() - 1;
    };
    struct Geo { int pos, nor, uv, cor, idx; };
    auto subir = [&](const GeoLocal& g) {
        Geo r{-1, -1, -1, -1, -1};
        size_t nv = g.pos.size() / 3;
        float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
        for (size_t i = 0; i < nv; i++) for (int k = 0; k < 3; k++) { mn[k] = std::min(mn[k], g.pos[i*3+k]); mx[k] = std::max(mx[k], g.pos[i*3+k]); }
        snprintf(buf, sizeof buf, ",\"min\":[%.5f,%.5f,%.5f],\"max\":[%.5f,%.5f,%.5f]", mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]);
        r.pos = addAcc(addView(g.pos.data(), g.pos.size() * 4, 34962), 5126, nv, "VEC3", buf);
        r.nor = addAcc(addView(g.nor.data(), g.nor.size() * 4, 34962), 5126, nv, "VEC3");
        if (g.uv.size() == nv * 2) r.uv = addAcc(addView(g.uv.data(), g.uv.size() * 4, 34962), 5126, nv, "VEC2");
        if (g.cor.size() == nv * 3) r.cor = addAcc(addView(g.cor.data(), g.cor.size() * 4, 34962), 5126, nv, "VEC3");
        r.idx = addAcc(addView(g.idx.data(), g.idx.size() * 4, 34963), 5125, g.idx.size(), "SCALAR");
        return r;
    };
    auto addMesh = [&](const std::string& nome, const Geo& g, int mat) {
        std::string at = "\"POSITION\":" + std::to_string(g.pos) + ",\"NORMAL\":" + std::to_string(g.nor);
        if (g.uv >= 0) at += ",\"TEXCOORD_0\":" + std::to_string(g.uv);
        if (g.cor >= 0) at += ",\"COLOR_0\":" + std::to_string(g.cor);
        meshesJ.push_back("{\"name\":\"" + jsonEscape(nome) + "\",\"primitives\":[{\"attributes\":{" + at + "},\"indices\":" +
                          std::to_string(g.idx) + ",\"material\":" + std::to_string(mat) + "}]}");
        return (int)meshesJ.size() - 1;
    };
    // Materiais: 0 terreno (textura de pintura), 1 agua, depois um por cor de objeto
    materiaisJ.push_back("{\"name\":\"Terreno\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0,\"roughnessFactor\":1}}");
    materiaisJ.push_back("{\"name\":\"Agua\",\"alphaMode\":\"BLEND\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.12,0.42,0.7,0.7],\"metallicFactor\":0,\"roughnessFactor\":0.1}}");
    std::map<std::string, int> matPorCor;
    auto materialObjeto = [&](Color c) {
        snprintf(buf, sizeof buf, "%.3f,%.3f,%.3f", c.r, c.g, c.b);
        auto it = matPorCor.find(buf);
        if (it != matPorCor.end()) return it->second;
        char b2[512]; snprintf(b2, sizeof b2, "{\"name\":\"Objeto\",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"baseColorFactor\":[%.3f,%.3f,%.3f,1],\"metallicFactor\":0,\"roughnessFactor\":0.9}}", c.r, c.g, c.b);
        materiaisJ.push_back(b2);
        matPorCor[buf] = (int)materiaisJ.size() - 1;
        return (int)materiaisJ.size() - 1;
    };
    std::vector<int> raizes;
    // terreno
    { Geo g = subir(geometriaTerreno(m)); int me = addMesh("Terreno", g, 0);
      nodesJ.push_back("{\"name\":\"Terreno\",\"mesh\":" + std::to_string(me) + "}"); raizes.push_back((int)nodesJ.size() - 1); }
    // agua (plano na altura do nivel)
    { GeoLocal w; float h = m.terrenoTamanho / 2, y = m.ambiente.nivelAgua;
      w.pos = {-h, y, -h,  h, y, -h,  h, y, h,  -h, y, h}; w.nor = {0,1,0, 0,1,0, 0,1,0, 0,1,0};
      w.uv = {0,0, 1,0, 1,1, 0,1}; w.idx = {0, 3, 1, 1, 3, 2};
      Geo g = subir(w); int me = addMesh("Agua", g, 1);
      nodesJ.push_back("{\"name\":\"Agua\",\"mesh\":" + std::to_string(me) + "}"); raizes.push_back((int)nodesJ.size() - 1); }
    // objetos: geometria compartilhada por tipo/asset, material por cor
    std::map<std::string, Geo> geos; std::map<std::string, int> malhas;
    for (const auto& o : m.objetos) {
        std::string chaveGeo = (o.tipo == "asset") ? "asset:" + std::to_string(o.asset) : o.tipo;
        if (!geos.count(chaveGeo)) {
            GeoLocal g = geometriaDoObjeto(m, o);
            if (g.idx.empty()) continue;
            geos[chaveGeo] = subir(g);
        }
        int mat = materialObjeto(corBaseObjeto(o));
        std::string chaveMesh = chaveGeo + "#" + std::to_string(mat);
        if (!malhas.count(chaveMesh)) malhas[chaveMesh] = addMesh(o.tipo == "asset" ? o.nome : o.tipo, geos[chaveGeo], mat);
        float y = (o.apoiar ? terr.alturaEm(o.pos.x, o.pos.z) : 0.0f) + o.pos.y;
        Quat q = quatEulerYXZ(o.rot);
        snprintf(buf, sizeof buf, "{\"name\":\"%s\",\"mesh\":%d,\"translation\":[%.4f,%.4f,%.4f],\"rotation\":[%.6f,%.6f,%.6f,%.6f],\"scale\":[%.4f,%.4f,%.4f]}",
                 jsonEscape(o.nome).c_str(), malhas[chaveMesh], o.pos.x, y, o.pos.z, q.x, q.y, q.z, q.w, o.escala.x, o.escala.y, o.escala.z);
        nodesJ.push_back(buf); raizes.push_back((int)nodesJ.size() - 1);
    }
    // textura de pintura do terreno (PNG embutido)
    std::vector<uint8_t> png = codificarPng(m.pintura.data(), m.pinturaN, m.pinturaN);
    int imgView = addView(png.data(), png.size(), 0);
    auto juntar = [](const std::vector<std::string>& v) { std::string r; for (size_t i = 0; i < v.size(); i++) { if (i) r += ","; r += v[i]; } return r; };
    std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"MAPFORGE 1.2.0\"},\"scene\":0,\"scenes\":[{\"name\":\"" +
        jsonEscape(m.nome) + "\",\"nodes\":[";
    for (size_t i = 0; i < raizes.size(); i++) json += (i ? "," : "") + std::to_string(raizes[i]);
    json += "]}],\"nodes\":[" + juntar(nodesJ) + "],\"meshes\":[" + juntar(meshesJ) + "],\"materials\":[" + juntar(materiaisJ) +
        "],\"textures\":[{\"source\":0,\"sampler\":0}],\"samplers\":[{\"magFilter\":9729,\"minFilter\":9987,\"wrapS\":33071,\"wrapT\":33071}]," +
        "\"images\":[{\"bufferView\":" + std::to_string(imgView) + ",\"mimeType\":\"image/png\"}]," +
        "\"accessors\":[" + juntar(accessors) + "],\"bufferViews\":[" + juntar(views) + "],\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]}";
    while (json.size() % 4) json += ' ';
    alinhar();
    std::vector<uint8_t> out;
    auto u32 = [&](uint32_t v) { out.insert(out.end(), {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}); };
    out.insert(out.end(), {'g', 'l', 'T', 'F'}); u32(2); u32((uint32_t)(12 + 8 + json.size() + 8 + bin.size()));
    u32((uint32_t)json.size()); u32(0x4E4F534Au); out.insert(out.end(), json.begin(), json.end());
    u32((uint32_t)bin.size()); u32(0x004E4942u); out.insert(out.end(), bin.begin(), bin.end());
    return out;
}

// OBJ unico com tudo no mundo (cor por vertice em "v x y z r g b"; sem MTL).
inline std::string exportarObj(const MapData& m) {
    Terrain terr; terr.mapa = const_cast<MapData*>(&m);
    std::string s; char buf[256]; size_t base = 1;
    s += "# MAPFORGE - mapa " + m.nome + "\n# cor por vertice: v x y z r g b\n";
    auto escreve = [&](const std::string& nome, const GeoLocal& g, const Mat4* modelo, const uint8_t* paint, Color tint) {
        s += "o " + nome + "\n";
        size_t nv = g.pos.size() / 3;
        Mat4 inv = modelo ? inversaAfim(*modelo) : Mat4();
        for (size_t i = 0; i < nv; i++) {
            Vec3 p{g.pos[i*3], g.pos[i*3+1], g.pos[i*3+2]};
            if (modelo) p = modelo->transformPoint(p);
            float r = 0.85f, gg = 0.85f, b = 0.85f;
            if (paint) {
                int pn = m.pinturaN; float T = m.terrenoTamanho;
                int pi = (int)clampf((g.uv[i*2]) * (pn - 1), 0, (float)(pn - 1)), pj = (int)clampf((g.uv[i*2+1]) * (pn - 1), 0, (float)(pn - 1));
                const uint8_t* px = &paint[((size_t)pj * pn + pi) * 4]; r = px[0] / 255.0f; gg = px[1] / 255.0f; b = px[2] / 255.0f; (void)T;
            } else if (g.cor.size() == nv * 3) { r = g.cor[i*3]; gg = g.cor[i*3+1]; b = g.cor[i*3+2]; }
            if (!paint) { r *= tint.r; gg *= tint.g; b *= tint.b; }
            snprintf(buf, sizeof buf, "v %.4f %.4f %.4f %.3f %.3f %.3f\n", p.x, p.y, p.z, r, gg, b); s += buf;
        }
        for (size_t i = 0; i < nv; i++) {
            Vec3 n{g.nor[i*3], g.nor[i*3+1], g.nor[i*3+2]};
            if (modelo) n = Vec3{inv.m[0]*n.x + inv.m[1]*n.y + inv.m[2]*n.z, inv.m[4]*n.x + inv.m[5]*n.y + inv.m[6]*n.z,
                                 inv.m[8]*n.x + inv.m[9]*n.y + inv.m[10]*n.z}.normalized();
            snprintf(buf, sizeof buf, "vn %.4f %.4f %.4f\n", n.x, n.y, n.z); s += buf;
        }
        for (size_t t = 0; t + 2 < g.idx.size(); t += 3) {
            size_t a = base + g.idx[t], b2 = base + g.idx[t+1], c = base + g.idx[t+2];
            snprintf(buf, sizeof buf, "f %zu//%zu %zu//%zu %zu//%zu\n", a, a, b2, b2, c, c); s += buf;
        }
        base += nv;
    };
    escreve("Terreno", geometriaTerreno(m), nullptr, m.pintura.data(), {1,1,1,1});
    for (const auto& o : m.objetos) {
        GeoLocal g = geometriaDoObjeto(m, o);
        if (g.idx.empty()) continue;
        Mat4 mt = matrizDoObjeto(m, terr, o);
        std::string nome = o.nome; for (char& c : nome) if (c == ' ') c = '_';
        escreve(nome, g, &mt, nullptr, corBaseObjeto(o));
    }
    return s;
}

} // namespace mf
