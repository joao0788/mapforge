// MAPFORGE — exportadores: script Lua para Roblox Studio/Rustudio e PNG.
// Lógica pura (Lua), testável no host.
#pragma once
#include "MapData.h"
#include "Terrain.h"
#include <sstream>
#include <cmath>

namespace mf {

inline std::string luaEscape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '"' || c == '\\') { r += '\\'; r += c; }
        else if (c == '\n') r += "\\n";
        else r += c;
    }
    return r;
}

// Gera o script Lua que recria o mapa no Roblox Studio/Rustudio.
// Terreno vira grade de Parts (aproximação), objetos viram Parts/Models,
// assets importados e texturas de imagem viram marcadores com aviso.
inline std::string exportarLua(const MapData& m) {
    Terrain terr; terr.mapa = const_cast<MapData*>(&m);
    std::ostringstream s;
    char buf[512];
    s << "-- MAPFORGE - mapa \"" << luaEscape(m.nome) << "\" exportado para Roblox Studio/Rustudio\n"
      << "-- Cole este script no Command Bar ou num Script em ServerScriptService e execute.\n"
      << "-- Assets importados e texturas de imagem viram marcadores: insira o modelo/imagem\n"
      << "-- no lugar marcado (posicao e escala ja estao certas).\n\n"
      << "local Lighting = game:GetService(\"Lighting\")\n"
      << "local mapa = workspace:FindFirstChild(\"MAPFORGE_" << luaEscape(m.nome) << "\")\n"
      << "if mapa then mapa:Destroy() end\n"
      << "mapa = Instance.new(\"Folder\")\n"
      << "mapa.Name = \"MAPFORGE_" << luaEscape(m.nome) << "\"\n"
      << "mapa.Parent = workspace\n\n";
    // Ambiente / Lighting
    snprintf(buf, sizeof buf, "Lighting.ClockTime = %.2f\n", m.ambiente.hora);
    s << buf;
    float fogEnd = lerpf(900.0f, 140.0f, clampf(m.ambiente.nevoa, 0, 1));
    snprintf(buf, sizeof buf, "Lighting.FogEnd = %.0f\nLighting.FogStart = %.0f\n", fogEnd, fogEnd * 0.35f);
    s << buf;
    s << "Lighting.Brightness = " << (m.ambiente.brilho * 2.0f) << "\n";
    if (m.ambiente.clima == "noite") s << "Lighting.Ambient = Color3.fromRGB(40, 45, 70)\n";
    else if (m.ambiente.clima == "por_do_sol") s << "Lighting.Ambient = Color3.fromRGB(120, 85, 70)\n";
    else if (m.ambiente.clima == "vulcao") s << "Lighting.Ambient = Color3.fromRGB(90, 45, 40)\n";
    else s << "Lighting.Ambient = Color3.fromRGB(110, 115, 125)\n";
    s << "local atmosfera = Lighting:FindFirstChildOfClass(\"Atmosphere\") or Instance.new(\"Atmosphere\", Lighting)\n"
      << "atmosfera.Density = " << (0.15f + m.ambiente.nevoa * 0.45f) << "\n\n";
    // Função auxiliar de Part
    s << "local function part(nome, tamanho, posicao, rotacaoY, cor, material, pai)\n"
      << "    local p = Instance.new(\"Part\")\n"
      << "    p.Name = nome\n"
      << "    p.Size = tamanho\n"
      << "    p.CFrame = CFrame.new(posicao) * CFrame.Angles(0, math.rad(rotacaoY or 0), 0)\n"
      << "    p.Color = cor\n"
      << "    p.Material = material or Enum.Material.SmoothPlastic\n"
      << "    p.Anchored = true\n"
      << "    p.TopSurface = Enum.SurfaceType.Smooth\n"
      << "    p.BottomSurface = Enum.SurfaceType.Smooth\n"
      << "    p.Parent = pai or mapa\n"
      << "    return p\n"
      << "end\n\n";
    // Terreno aproximado em grade de blocos (amostra 33x33)
    s << "-- Terreno (aproximacao em blocos; para Terrain de verdade use as alturas do pacote .json)\n"
      << "local terreno = Instance.new(\"Folder\", mapa) terreno.Name = \"Terreno\"\n";
    int amostras = 33;
    float celula = m.terrenoTamanho / (amostras - 1);
    for (int j = 0; j < amostras; j++)
        for (int i = 0; i < amostras; i++) {
            float x = -m.terrenoTamanho/2 + i * celula;
            float z = -m.terrenoTamanho/2 + j * celula;
            float h = terr.alturaEm(x, z);
            // cor da pintura no ponto
            int pn = m.pinturaN;
            int pi = (int)clampf((x + m.terrenoTamanho/2) / m.terrenoTamanho * (pn - 1), 0, pn - 1);
            int pj = (int)clampf((z + m.terrenoTamanho/2) / m.terrenoTamanho * (pn - 1), 0, pn - 1);
            const uint8_t* px = &m.pintura[(pj * pn + pi) * 4];
            float alturaBloco = std::max(1.0f, h + 4.0f);
            snprintf(buf, sizeof buf,
                "part(\"Bloco\", Vector3.new(%.2f, %.2f, %.2f), Vector3.new(%.2f, %.2f, %.2f), 0, "
                "Color3.fromRGB(%d, %d, %d), Enum.Material.Grass, terreno)\n",
                celula + 0.05f, alturaBloco, celula + 0.05f, x, h - alturaBloco/2 + 0.0f, z,
                px[0], px[1], px[2]);
            s << buf;
        }
    // Água
    snprintf(buf, sizeof buf,
        "\nlocal agua = part(\"Agua\", Vector3.new(%.1f, 1, %.1f), Vector3.new(0, %.2f, 0), 0, "
        "Color3.fromRGB(40, 120, 190), Enum.Material.Glass)\n"
        "agua.Transparency = 0.35\nagua.CanCollide = false\n\n",
        m.terrenoTamanho, m.terrenoTamanho, m.ambiente.nivelAgua);
    s << buf;
    // Objetos
    s << "-- Objetos\n";
    for (const auto& o : m.objetos) {
        float yBase = o.apoiar ? terr.alturaEm(o.pos.x, o.pos.z) : 0.0f;
        float y = yBase + o.pos.y;
        Color cor = o.usarCor ? o.cor : Color{0.8f, 0.8f, 0.8f, 1};
        std::string material = "Enum.Material.SmoothPlastic";
        if (!o.textura.empty() && o.textura.rfind("img:", 0) != 0) {
            int mi = indiceMaterial(o.textura);
            cor = materiais()[mi].cor;
            material = std::string("Enum.Material.") + materiais()[mi].roblox;
        }
        if (o.tipo == "spawn") {
            snprintf(buf, sizeof buf,
                "local spawn = Instance.new(\"SpawnLocation\")\n"
                "spawn.Name = \"%s\"\nspawn.Size = Vector3.new(6, 1, 6)\n"
                "spawn.CFrame = CFrame.new(%.2f, %.2f, %.2f) * CFrame.Angles(0, math.rad(%.1f), 0)\n"
                "spawn.Anchored = true\nspawn.Neutral = true\nspawn.Parent = mapa\n",
                luaEscape(o.nome).c_str(), o.pos.x, y + 0.5f, o.pos.z, o.rot.y);
            s << buf;
        } else if (o.tipo == "luz") {
            snprintf(buf, sizeof buf,
                "local luzPart = part(\"%s\", Vector3.new(1, 1, 1), Vector3.new(%.2f, %.2f, %.2f), 0, "
                "Color3.fromRGB(255, 230, 170), Enum.Material.Neon)\n"
                "local luz = Instance.new(\"PointLight\", luzPart)\n"
                "luz.Range = %.1f\nluz.Brightness = 2\n",
                luaEscape(o.nome).c_str(), o.pos.x, y + 3.0f * o.escala.y, o.pos.z, 18.0f * o.escala.x);
            s << buf;
        } else if (o.tipo == "asset") {
            std::string nomeAsset = (o.asset >= 0 && o.asset < (int)m.assets.size())
                ? m.assets[o.asset].nome : std::string("asset");
            snprintf(buf, sizeof buf,
                "-- MARCADOR DE ASSET: insira aqui o modelo \"%s\" (importado no MAPFORGE)\n"
                "local marcador = part(\"MARCADOR_%s\", Vector3.new(%.2f, %.2f, %.2f), "
                "Vector3.new(%.2f, %.2f, %.2f), %.1f, Color3.fromRGB(255, 170, 0), Enum.Material.Neon)\n"
                "marcador.Transparency = 0.5\nmarcador.CanCollide = false\n",
                luaEscape(nomeAsset).c_str(), luaEscape(o.nome).c_str(),
                4.0f * o.escala.x, 4.0f * o.escala.y, 4.0f * o.escala.z,
                o.pos.x, y + 2.0f * o.escala.y, o.pos.z, o.rot.y);
            s << buf;
        } else {
            // objeto da biblioteca: caixa representativa com tamanho aproximado por tipo
            float sx = 3, sy = 3, sz = 3;
            if (o.tipo == "casa") { sx = 10; sy = 7; sz = 9; }
            else if (o.tipo == "torre") { sx = 6; sy = 16; sz = 6; }
            else if (o.tipo == "parede") { sx = 8; sy = 5; sz = 1; }
            else if (o.tipo == "ponte") { sx = 14; sy = 1; sz = 4; }
            else if (o.tipo == "arvore" || o.tipo == "palmeira" || o.tipo == "pinheiro") { sx = 3; sy = 8; sz = 3; }
            else if (o.tipo == "montanha") { sx = 16; sy = 12; sz = 16; }
            else if (o.tipo == "cerca") { sx = 6; sy = 2.4f; sz = 0.6f; }
            else if (o.tipo == "rampa") { sx = 5; sy = 3; sz = 8; }
            snprintf(buf, sizeof buf,
                "part(\"%s\", Vector3.new(%.2f, %.2f, %.2f), Vector3.new(%.2f, %.2f, %.2f), %.1f, "
                "Color3.fromRGB(%d, %d, %d), %s)\n",
                luaEscape(o.nome).c_str(),
                sx * o.escala.x, sy * o.escala.y, sz * o.escala.z,
                o.pos.x, y + sy * o.escala.y / 2, o.pos.z, o.rot.y,
                (int)(clampf(cor.r,0,1)*255), (int)(clampf(cor.g,0,1)*255), (int)(clampf(cor.b,0,1)*255),
                material.c_str());
            s << buf;
            if (!o.textura.empty() && o.textura.rfind("img:", 0) == 0) {
                s << "-- AVISO: \"" << luaEscape(o.nome) << "\" usa textura de imagem \""
                  << luaEscape(o.textura.substr(4))
                  << "\"; suba a imagem no Roblox e aplique como Texture/Decal.\n";
            }
        }
    }
    s << "\nprint(\"MAPFORGE: mapa " << luaEscape(m.nome) << " recriado com \" .. #mapa:GetDescendants() .. \" instancias\")\n";
    return s.str();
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

} // namespace mf
