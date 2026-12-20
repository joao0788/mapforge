# MAPFORGE — Engine de Mapas 3D

**Criado por Joao — [@b13_coringadas](https://youtube.com/@b13_coringadas)**

Engine de mapas 3D **nativa em C++17 + OpenGL ES 3.0** para Android.
Sem HTML, sem WebView, sem JavaScript, sem engine de terceiros: o
renderizador, o terreno, os materiais, os importadores, os
exportadores e toda a interface do editor são desenhados pelo próprio
motor em C++. A casca Android (Java) só cuida da janela, do toque e
do seletor de arquivos, conversando com o motor via JNI.

O app abre **limpo**, como as engines profissionais: terreno plano
com grade, céu, luz e spawn — viewport 3D no centro, UI profissional
neutra ao redor (sem neon). O modelo de mapa segue o padrão das
engines: terreno heightmap editável por pincel (estilo Unity
Terrain / Unreal Landscape), pintura de materiais, água, objetos
instanciados sobre o terreno.

## Funções

- **Renderizador OpenGL ES 3.0** — malhas com normais/UV/cor por
  vértice, luz direcional + ambiente, névoa, céu procedural em
  shader com hora do dia (sol, lua, estrelas, nuvens), água com
  shader animado, partículas de chuva/neve.
- **Terreno heightmap** — pincel esculpir (levantar, abaixar,
  suavizar, achatar) com tamanho/força e anel de prévia; pintura de
  22 materiais por categoria (grama, areia, terra, pedra, rocha,
  neve, gelo, lama, cascalho, concreto, asfalto, tijolo, madeira,
  metal, telha, lava, água rasa, cristal, neon...) arrastando o
  dedo; preencher tudo; desfazer/refazer.
- **Texturas** — procedurais geradas em código para cada material +
  importar PNG/JPG do aparelho e aplicar a objetos e ao chão, com
  repetição ajustável.
- **Objetos** — biblioteca modelada em código (árvore, palmeira,
  pinheiro, pedra, montanha, cristal, casa, parede, rampa, caixa,
  cerca, torre, ponte, barril, poste, spawn, luz, bloco): adicionar,
  selecionar tocando (raycast), mover arrastando sobre o terreno,
  girar, escalar uniforme/por eixo (0.5x/1x/2x/4x + campos),
  duplicar, apagar. Gizmo de mover com setas X/Y/Z.
- **Explorer + Propriedades** — lista de objetos e campos editáveis
  (nome, posição, rotação, escala, cor, textura), painéis
  recolhíveis, tudo em pt-BR e por toque.
- **Importar assets 3D** — OBJ e STL (ASCII e binário) e GLB básico
  (primeira malha, com normais e UV).
- **Ambiente** — hora do dia, presets (dia, pôr do sol, noite,
  chuva, neve, vulcão), névoa, brilho, nível da água.
- **Play** — passear pelo mapa com joystick virtual, pulo e
  gravidade sobre o terreno (teste de mapa, sem gameplay).
- **Salvar/exportar** — mapas em JSON próprio com autosave; pacote
  `.json` completo importável de volta; script **Lua** para Roblox
  Studio/Rustudio (objetos, terreno aproximado em blocos, materiais,
  Lighting, SpawnLocation, PointLight, assets como marcadores);
  foto PNG do mapa.

## Arquitetura

```
engine/     Math.h (vetores/matrizes/raycast), Mesh.h (primitivas),
            Renderer.h (OpenGL ES 3.0, shaders GLSL, UI 2D, fonte)
editor/     MapData.h (modelo + JSON), Terrain.h (heightmap/pintura),
            Objects.h (biblioteca), Importers.h (OBJ/STL/GLB),
            Export.h (Lua/PNG), Theme.h (tema profissional),
            Editor.h (estado, UI, toque, Play)
platform/   android/main_jni.cpp (ponte JNI)
android/    casca mínima: Activity + GLSurfaceView + seletor de
            arquivos (Java), Gradle/CMake/NDK
assets/     icons/ — Tabler Icons (MIT), PNG usados na UI
docs/       UI-UX.md (especificação de interface) + mockup
tests/      host_tests.cpp — testes de lógica compiláveis no PC
```

Ícones: [Tabler Icons](https://tabler.io/icons), licença MIT —
veja `assets/icons/LICENSE-tabler-icons.txt`.

## Como compilar

Requer JDK 17, Android SDK (platform 34, build-tools 34), NDK
26.1.10909125 e CMake 3.22.1.

**GitHub Actions (recomendado):** o workflow
`.github/workflows/build-apk.yml` compila e publica o artefato
`mapforge-debug-apk` a cada push na `main`.

**Local com Gradle:**

```bash
cd android
gradle assembleDebug
# APK em android/app/build/outputs/apk/debug/
```

**Local sem Gradle** (NDK + aapt2 + d8 + apksigner direto):

```bash
./build.sh
# APK em build/manual/mapforge-v1.0.0.apk
```

**Testes de lógica no PC:**

```bash
g++ -std=c++17 -O2 -o /tmp/mapforge_tests tests/host_tests.cpp
/tmp/mapforge_tests
```

## Limitações conhecidas (v1.0.0)

- Não testado em aparelho físico ainda — gestos, toque e
  desempenho dependem do teste no celular.
- GLB lê a primeira malha (sem animações/materiais PBR completos).
- No Lua exportado, o terreno vira blocos aproximados e assets
  importados/texturas de imagem viram marcadores para substituir.
- A fonte da UI é bitmap própria (maiúsculas, sem acentos nos
  rótulos); Explorer/Propriedades são painéis recolhíveis, ainda
  não folhas deslizantes completas.
