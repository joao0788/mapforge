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

## Novidades da v1.2.0

- **Sombras em tempo real** (mapa de sombras com suavização PCF) + luz hemisférica; botão
  em Ambiente. Se o aparelho não suportar, o app segue sem sombras automaticamente.
- **Água corrigida**: o plano da água estava com a face virada para baixo e nunca aparecia
  vista de cima. O mapa novo agora nasce seco (água abaixo do chão).
- **Grade com transparência de verdade** (antes aparecia como linhas brancas sólidas).
- **Desfazer/refazer também para objetos** (adicionar, apagar, mover, girar, escalar,
  duplicar, espalhar) e para mudança de resolução.
- **Seleção que respeita a rotação** do objeto (caixa orientada, não alinhada aos eixos).
- **Terreno**: abas Esculpir/Gerar; pincel de **Ruído**; **Erodir** (erosão térmica);
  **Suavizar tudo**; **resolução 65 / 129 / 193** (a pintura sobe para 512).
  O pincel só varre a área tocada (bem mais rápido).
- **Exportar Lua com Terrain real do Roblox** (`Terrain:FillBlock`, materiais pela pintura,
  água) e **Models de várias Parts** (árvore, casa, torre...) em vez de caixas.
- **Exportar GLB** (Blender/Unity/Godot/Roblox, com cores e textura do terreno) e **OBJ**.
- **Importador GLB reescrito**: lê hierarquia de nós, várias malhas, cores do material,
  stride, índices 8/16/32 bits (antes falhava em arquivos comuns). Assets importados agora
  mantêm cores. Simplificação por agrupamento de vértices (não abre buracos).
- **Arquivos corrompidos** não travam mais o leitor de JSON; mapas são validados ao abrir.
- Culling por frustum/distância e cache de uniforms (mais FPS com muitos objetos).
- Grade de arrasto opcional (1 m) no modo Mover.

## Funções

- **Renderizador OpenGL ES 3.0** — malhas com normais/UV/cor por
  vértice, luz direcional + ambiente, névoa, céu procedural em
  shader com hora do dia (sol, lua, estrelas, nuvens), água com
  shader animado, partículas de chuva/neve.
- **Gerador de terreno (v1.1.0)** — presets **Ilha, Montanhas, Vale
  e Planície** com ruído fBm determinístico por seed (a seed aparece
  no painel e muda a cada geração), pintura automática por
  altura/inclinação (areia na margem, grama/floresta, rocha na
  encosta, neve no topo) e nível de água coerente com o preset.
  Desfazer volta ao terreno anterior.
- **Terreno heightmap** — pincel esculpir (levantar, abaixar,
  suavizar, achatar e **platô** em degraus) com tamanho, força,
  **suavidade da borda** e forma **circular ou quadrada**; pintura de
  22 materiais por categoria arrastando o dedo; modo **Caminho** que
  pinta e nivela o terreno sob o pincel (estrada/trilha); preencher
  tudo; desfazer/refazer.
- **Espalhar natureza (v1.1.0)** — scatter de árvores, pinheiros,
  pedras ou misto ao redor da câmera, com quantidade e raio
  ajustáveis, rotação/escala aleatórias, respeitando altura do
  terreno, água e encostas fortes; botão para limpar os espalhados.
- **Interface responsiva (v1.1.0)** — UI em unidades lógicas
  (base 720p) escalada pela altura da tela; **abas laterais
  redimensionáveis arrastando a borda** (alça azul com pegada),
  recolhíveis pelo botão `<<`/`>>` do cabeçalho e reabertas pela
  aba lateral; textos truncados com `..` em vez de vazar dos
  painéis; alvos de toque maiores.
- **Texturas** — procedurais geradas em código para cada material +
  importar PNG/JPG do aparelho e aplicar a objetos e ao chão, com
  repetição ajustável.
- **Objetos** — biblioteca modelada em código (árvore, palmeira,
  pinheiro, pedra, montanha, cristal, casa, parede, rampa, caixa,
  cerca, torre, ponte, barril, poste, spawn, luz, bloco): adicionar,
  selecionar tocando (raycast), mover arrastando sobre o terreno,
  girar, escalar uniforme/por eixo (0.5x/1x/2x/4x + campos),
  duplicar, apagar. Gizmo de mover com setas X/Y/Z (visual).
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
# APK em build/manual/mapforge-v1.1.0.apk
```

**Testes de lógica no PC:**

```bash
g++ -std=c++17 -O2 -o /tmp/mapforge_tests tests/host_tests.cpp
/tmp/mapforge_tests
```

## Limitações conhecidas (v1.1.0)

- A v1.0.1 foi testada no celular do Joao (UI renderizando, terreno
  esculpido e objeto selecionado no print); a v1.1.0 ainda depende
  do reteste dele para confirmar arrasto das abas, gerador e
  scatter no aparelho.
- GLB lê a primeira malha (sem animações/materiais PBR completos).
- No Lua exportado, o terreno vira blocos aproximados e assets
  importados/texturas de imagem viram marcadores para substituir.
- A v1.2.0 foi testada no PC com OpenGL ES por software (capturas e 76 checagens
  automáticas), mas ainda precisa de teste no celular, principalmente as sombras.
- A fonte da UI é bitmap própria (maiúsculas, sem acentos nos
  rótulos); Explorer/Propriedades são painéis recolhíveis, ainda
  não folhas deslizantes completas.
