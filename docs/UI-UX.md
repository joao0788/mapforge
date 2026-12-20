# MAPFORGE — Especificação de UI/UX

> Engine de mapas 3D nativa em C++ (Android, landscape, toque + mouse).
> Direção do Joao: **UI/UX profissional, sem neon, sem estética gamer chamativa.**
> Este documento é a referência visual e de interação para quem implementa a interface.
> Mockup de referência: `docs/ui-mockup.png` (wireframe limpo do layout principal).

---

## 1. Pesquisa — o que os editores profissionais fazem (e o que adotamos)

### 1.1 O padrão universal dos editores 3D

Roblox Studio, Unity, Unreal, Blender e Godot convergem para a mesma anatomia,
mudando só o lado de cada painel:

| Região | Roblox Studio | Unity | Unreal | Blender | Godot | **MAPFORGE** |
|---|---|---|---|---|---|---|
| Barra superior | abas de ferramentas | transform + Play | toolbar + Play | workspaces | menus + workspaces + Play | **menu do projeto + ferramentas + Play** |
| Centro | viewport 3D | Scene view | viewport | 3D viewport | viewport | **viewport 3D (máxima área possível)** |
| Árvore de objetos | Explorer (direita) | Hierarchy (esquerda) | World Outliner (direita) | Outliner (direita) | Scene dock (esquerda) | **Explorer (direita, recolhível)** |
| Propriedades | Properties (direita) | Inspector (direita) | Details (direita) | Properties (direita) | Inspector (direita) | **Propriedades (direita, abaixo/aba do Explorer)** |
| Assets | Toolbox | Project (baixo) | Content Browser (baixo) | Asset Browser | FileSystem (esquerda) | **Toolbox (esquerda, recolhível)** |
| Ferramentas do modo | ribbon | toolbar | modos (Select/Landscape/Foliage) | toolbar do workspace | toolbar do viewport | **coluna de modos à esquerda + opções contextuais** |

Conclusões adotadas:

1. **Viewport é o rei.** Toda decisão de layout protege a área 3D central. Painéis
   existem para servir à viewport, nunca para competir com ela. No celular, painel
   aberto é painel temporário (folha que desliza e fecha), não coluna fixa.
2. **Explorer + Propriedades andam juntos.** Selecionar na árvore destaca no 3D e
   vice-versa; Propriedades mostra só o objeto selecionado, agrupado por seção
   (Transformação, Aparência, Comportamento), com valores digitáveis para precisão —
   arrastar é rápido, digitar é exato. Os dois caminhos sempre disponíveis.
3. **Modos de trabalho, não botões soltos.** Como o Unreal (Select / Landscape /
   Foliage) e os workspaces do Blender, o MAPFORGE tem **modos**: Objetos, Terreno,
   Pintura, Ambiente. Trocar de modo troca as ferramentas e o painel contextual,
   sem poluir a tela com tudo ao mesmo tempo.
4. **Gizmo com cores de eixo universais.** X = vermelho, Y = verde, Z = azul em
   todos os editores; o usuário lê orientação sem pensar. Manter exatamente isso
   (cores dessaturadas, ver §3.4) em gizmos, campos X/Y/Z e grade.
5. **Seleção com contorno quente.** Blender usa laranja; Unity/Unreal usam destaque
   claro. Adotamos contorno âmbar discreto no objeto + linha destacada no Explorer —
   mesma cor nos dois lugares, para o olho conectar seleção da lista com a do 3D.
6. **Tema escuro neutro é o padrão da categoria.** Blender, Unity (dark), Unreal,
   Godot e Roblox Studio (dark) usam cinzas-carvão planos, sem gradiente decorativo,
   com **um** acento de cor contido. Densidade com ordem: muita informação, cada
   elemento com função e lugar fixo.

### 1.2 Diretrizes de toque (Material Design / Apple HIG / WCAG)

- **Alvo de toque mínimo: 48×48 dp** (Material Design), com **≥ 8 dp** entre alvos
  vizinhos. O ícone visual pode ter 24 dp; a área que responde ao toque é 48 dp.
  Apple HIG pede 44×44 pt — projetar para 48 satisfaz os dois.
- **Grade de 8 dp** (4 dp para detalhe fino) em espaçamentos, margens e tamanhos.
- **Contraste WCAG AA:** texto normal ≥ **4.5:1**, texto grande e componentes de
  interface (ícones, bordas de controle, estados) ≥ **3:1** contra o fundo.
- **Cor nunca é o único sinal.** Estado selecionado = cor + forma/peso (fundo +
  texto em negrito, ou contorno). Vale para daltonismo e para tela no sol.
- **Polegar manda no celular.** Em landscape com as duas mãos, as zonas naturais
  são os cantos inferiores esquerdo/direito. Ações frequentes (modos, pincel,
  Play, desfazer) ficam nas bordas laterais/inferior; ações raras ou destrutivas
  (apagar projeto, configurações) longe do polegar, no topo.
- **Sem hover como requisito.** No toque não existe passar o mouse: tudo que é
  importante está visível ou a um toque de distância. Tooltip é bônus do mouse.
- **Manipulação direta.** Tocar na coisa em si (objeto, terreno, alça do gizmo),
  não em proxies. Arrastar o objeto move o objeto; arrastar no terreno pinta.

### 1.3 Terreno e pintura — padrões de UX

Editores de terreno (Unreal Landscape, Unity Terrain, Godot e ferramentas
dedicadas) compartilham o mesmo fluxo, que adotamos:

- Escolher **ferramenta** (levantar, abaixar, suavizar, achatar, pintar) →
  ajustar **raio e força** do pincel → **arrastar sobre o terreno**.
- **Anel de prévia do pincel** seguindo o dedo/cursor sobre o terreno, mostrando
  raio e queda suave (falloff) antes de aplicar. Sem isso o usuário pinta no escuro.
- **Paleta de materiais com miniaturas** (swatches com a textura real), nome
  embaixo, agrupadas por categoria. Material selecionado com contorno claro.
- Na pintura, "força" vira **opacidade**: pincel fraco deposita camada translúcida
  que acumula ao passar de novo (comportamento de aerógrafo), borda sempre suave.
- **Cada pincelada (do encostar ao soltar o dedo) = um passo de desfazer.**
- Achatar nivela para a altura do ponto onde o pincel encostou primeiro.

### 1.4 Tema escuro bem feito (e por que nada de neon)

Pesquisa de design de ferramentas profissionais converge em:

- Fundo **cinza-carvão, nunca preto puro** (#000000 achata a hierarquia e o
  contraste com texto branco puro causa halação — a letra "vaza" e cansa).
  Faixa profissional: fundos entre `#1A1A1C` e `#2C2C2E`, texto `#E8E8EA`.
- **Profundidade por degraus de cinza** (5–7 tons), não por sombra nem gradiente:
  superfície mais alta = cinza um passo mais claro. Sombra some em tema escuro.
- **Um único acento** para interação/seleção; cores de status (vermelho/verde/
  âmbar) reservadas ao significado. Acento saturado em fundo escuro "vibra" e
  brilha — é exatamente o efeito neon que o Joao vetou. Acento profissional é
  dessaturado e usado em área pequena.
- Tema escuro de editor não é "modo noturno de app de consumo": ele existe para
  **não competir com a cena 3D**. A UI é neutra para a cor do mapa ser a cor da tela.
  Por isso também oferecemos tema claro opcional com a mesma estrutura.

---

## 2. Princípios de design do MAPFORGE

1. **Profissional e neutro.** Cinzas, um acento azul-acinzentado contido, tipografia
   limpa. Nada de neon, brilho, gradiente chamativo, contorno luminoso ou fonte
   "gamer". A referência é Blender/Unity/Unreal, não jogo mobile.
2. **A cena é a cor; a UI é o cinza.** Cor saturada só aparece onde significa algo:
   material do terreno, eixo do gizmo, seleção, erro. Se tudo chama atenção,
   nada chama.
3. **Viewport máxima.** Painéis recolhem; no celular viram folhas temporárias.
   Estado de repouso da tela = mapa grande + ferramentas essenciais nas bordas.
4. **Modos claros, ferramentas contextuais.** Objetos / Terreno / Pintura /
   Ambiente. A tela mostra só as ferramentas do modo atual.
5. **Poucos toques para o fluxo comum.** Pintar um material: 2 toques + arrastar.
   Adicionar objeto: 2 toques. Escalar: selecionar + arrastar alça. Nada de
   menu dentro de menu para ação frequente.
6. **Precisão quando precisa.** Todo arrasto tem equivalente numérico digitável
   (posição, rotação, escala, raio/força do pincel) e snap opcional à grade.
7. **Perdão embutido.** Desfazer/refazer sempre visíveis, autosave silencioso,
   confirmação só para destruição irreversível (apagar projeto/mapa).
8. **Consistência absoluta.** Mesmo componente = mesmo visual em todo o app.
   Cor de eixo, cor de seleção e cor de acento significam a mesma coisa em
   qualquer tela. Ícones de uma família só, mesmo traço, mesmo tamanho.
9. **Legível no celular, denso sem apertar.** Alvos de 48 dp, texto mínimo
   12 sp, espaçamento em grade de 8. Densidade de ferramenta profissional,
   não de app de consumo — mas nunca abaixo do mínimo de toque.
10. **Feedback imediato e discreto.** Toque responde em < 100 ms (estado
    pressionado), ação concluída confirma sem festa (toast curto, sem animação
    longa). Animação de UI: 120–200 ms, só para orientar (folha deslizando),
    nunca decorativa.

---

## 3. Paleta de cores

### 3.1 Tema escuro (padrão)

| Token | Hex | Uso |
|---|---|---|
| `bg/app` | `#1E1E20` | fundo geral atrás dos painéis |
| `bg/panel` | `#262628` | painéis laterais, barra superior |
| `bg/panel-alt` | `#2C2C2E` | cabeçalho de seção, linha alternada |
| `bg/control` | `#333336` | botão, campo, slider (repouso) |
| `bg/control-hover` | `#3A3A3D` | hover (mouse) |
| `bg/control-pressed` | `#424246` | pressionado |
| `bg/selected` | `#2E4258` | linha/botão selecionado (azul-acinzentado) |
| `border/subtle` | `#3A3A3D` | divisórias, contorno de painel |
| `border/control` | `#4A4A4E` | contorno de campo/botão |
| `text/primary` | `#ECECEE` | texto principal (≈13:1 sobre `bg/panel`) |
| `text/secondary` | `#B8B8BC` | rótulos, valores secundários (≈7:1) |
| `text/muted` | `#8E8E93` | dicas, placeholder (≥4.5:1 sobre painel) |
| `text/disabled` | `#5C5C60` | desativado |
| `accent` | `#5B8DB8` | acento único: foco, aba ativa, slider, link |
| `accent/pressed` | `#4A7AA3` | acento pressionado |
| `selection` | `#D98E4A` | contorno do objeto selecionado no 3D (âmbar contido) |
| `success` | `#6FA287` | salvo, ok (dessaturado) |
| `warning` | `#C9A44C` | aviso |
| `danger` | `#C25E5E` | apagar, erro (dessaturado, nunca neon) |
| `viewport/overlay` | `#000000` a 45% | véu atrás de folha/modal |

Regras: sem preto puro, sem branco puro, sem gradiente em painel/botão.
Acento ocupa no máximo ~5% da área da tela. `selection` âmbar só no contorno
3D e no marcador da linha do Explorer.

### 3.2 Tema claro (opcional, mesma estrutura)

| Token | Hex |
|---|---|
| `bg/app` | `#E8E8EA` |
| `bg/panel` | `#F4F4F6` |
| `bg/panel-alt` | `#ECECEE` |
| `bg/control` | `#FFFFFF` |
| `bg/control-hover` | `#F0F0F2` |
| `bg/control-pressed` | `#E2E2E6` |
| `bg/selected` | `#D6E4F2` |
| `border/subtle` | `#D8D8DC` |
| `border/control` | `#C2C2C8` |
| `text/primary` | `#1C1C1E` |
| `text/secondary` | `#48484C` |
| `text/muted` | `#6E6E73` |
| `accent` | `#2F6BA3` |
| `selection` | `#B96F2E` |
| `success` / `warning` / `danger` | `#3E7A5C` / `#9A7B24` / `#A63D3D` |

### 3.3 Contraste (WCAG AA)

- `text/primary` sobre qualquer `bg/*`: ≥ 7:1 nos dois temas.
- `text/secondary`: ≥ 4.5:1. `text/muted`: ≥ 4.5:1 sobre `bg/panel`
  (se cair abaixo em algum fundo, escurecer/clarear o token, nunca aceitar).
- Ícones e contornos de controle: ≥ 3:1 contra o fundo adjacente.
- Texto sobre `bg/selected`: usar `text/primary` (não branco puro).

### 3.4 Cores de eixo (fixas, dessaturadas)

| Eixo | Hex (escuro) | Uso |
|---|---|---|
| X | `#C25E5E` | gizmo, rótulo do campo X |
| Y | `#6FA287` | gizmo, rótulo do campo Y |
| Z | `#5B8DB8` | gizmo, rótulo do campo Z |

Mesmas cores no gizmo, nos campos numéricos e no indicador de orientação da
viewport. Nunca reutilizar essas cores para outra coisa.

---

## 4. Tipografia

- **Fonte:** Inter (a mesma adotada pelo Blender 4.x; excelente em tamanhos
  pequenos e tema escuro) embutida no app (Regular/Medium/SemiBold).
  Alternativa sem embutir: Roboto do sistema Android. Números tabulares
  (largura fixa) obrigatórios nos campos de valor, para o número não "dançar".
- **Escala (sp, celular):**

| Estilo | Tamanho/peso | Uso |
|---|---|---|
| Título de painel | 15 SemiBold | "Explorer", "Propriedades", nome do mapa |
| Seção | 12 SemiBold, maiúsculas, tracking +0.5 | "TRANSFORMAÇÃO", "MATERIAIS" |
| Corpo/rótulo | 13 Regular/Medium | linhas de lista, rótulos de campo |
| Valor numérico | 13 Medium tabular | posição, escala, raio do pincel |
| Botão | 13 Medium | ações |
| Legenda/dica | 12 Regular `text/muted` | ajuda curta, status |
| Mínimo absoluto | 11 | só metadado (contagem de objetos, FPS) |

- Altura de linha 1.35×. Texto nunca abaixo de 12 sp em controle interativo.
- Sentence case nos rótulos ("Adicionar objeto"), maiúsculas só em título de
  seção. Sem fonte decorativa em nenhum lugar, inclusive logo da tela inicial
  (Inter SemiBold com tracking leve basta).

---

## 5. Layout da tela do editor

### 5.1 Tela maior (tablet/desktop, largura ≥ 840 dp) — painéis fixos

```
┌────────────────────────────────────────────────────────────────────────┐
│ ☰ MAPFORGE · nome-do-mapa ▾   ↶ ↷   [Objetos|Terreno|Pintura|Amb.]  ▶ Play  ⤴ Exportar │  barra superior 48dp
├──────────┬──────────────────────────────────────────────┬──────────────┤
│ TOOLBOX  │                                              │  EXPLORER    │
│ (busca)  │                                              │  🔍 buscar   │
│ grade de │              VIEWPORT 3D                     │  ▾ Workspace │
│ objetos/ │        (gizmo, anel do pincel,               │    Casa      │
│ assets   │         indicador de eixos)                  │    Árvore 1  │
│          │                                              │  ▸ Terreno   │
│          ├──────────────────────────────────────────────┤              │
│          │ opções do modo atual (pincel, snap, grade)   │ PROPRIEDADES │
├──────────┴──────────────────────────────────────────────┴──────────────┤
│ status: objeto selecionado · posição do cursor · autosave ✓ · 60 fps   │  barra de status 28dp
└────────────────────────────────────────────────────────────────────────┘
  248dp                  flexível (≥ 50% da largura)            280dp
```

### 5.2 Celular landscape (largura < 840 dp) — viewport máxima + folhas

```
┌────────────────────────────────────────────────────────────────┐
│ ☰ nome-do-mapa      ↶ ↷                    ▶ Play   ⤴ Exportar │ 48dp
├────┬──────────────────────────────────────────────────────┬────┤
│ ▦  │                                                      │ ☰≡ │ ← Explorer (folha direita)
│ ⛰  │                 VIEWPORT 3D                          │ ⚙  │ ← Propriedades (folha direita)
│ 🖌  │                                                      │    │
│ ☀  │                                                      │    │
├────┴──────────────────────────────────────────────────────┴────┤
│ [opções do modo: raio ──●── força ──●──]  [paleta de materiais ▸]│ faixa contextual 56dp
└────────────────────────────────────────────────────────────────┘
 56dp coluna de modos (esquerda)      botões de painel (direita, 48dp)
```

Regras do celular:

- **Coluna de modos à esquerda (56 dp):** Objetos, Terreno, Pintura, Ambiente.
  Ícone + rótulo curto embaixo (9–10 sp é exceção aqui; preferir ícone 24 dp +
  rótulo 10 sp, alvo total 56×56 dp). Modo ativo: fundo `bg/selected` + barra
  de acento de 3 dp na borda esquerda + rótulo em Medium.
- **Toolbox** abre como folha deslizando da esquerda (largura 300 dp ou 80% da
  tela, o menor), por cima da viewport, com véu de 45%. Fecha tocando fora,
  no ✕ ou ao escolher um objeto (o objeto entra no centro da vista e a folha
  fecha — fluxo de 2 toques).
- **Explorer e Propriedades** são folhas da direita, uma de cada vez, mesma
  largura. Selecionar objeto na viewport **não** abre folha sozinho (não roubar
  a tela); o botão Propriedades ganha um ponto indicador. Toque longo no objeto
  abre Propriedades direto.
- **Faixa contextual inferior (56 dp)** mostra só as opções do modo atual:
  pincel (raio/força) no Terreno/Pintura; snap/grade/duplicar/apagar em Objetos;
  hora do dia/preset em Ambiente. É a zona do polegar — o que se ajusta toda
  hora mora aqui.
- **Paleta de materiais** (modo Pintura): faixa horizontal rolável de swatches
  48×48 dp com nome embaixo, acima da faixa contextual, ou folha inferior
  expansível com grade por categoria. Material atual sempre visível na faixa.
- Barra superior enxuta: menu do projeto, nome do mapa, desfazer/refazer,
  Play, Exportar. Nada além disso no celular.
- Áreas seguras: respeitar recorte de câmera/gestos do Android; nenhum controle
  a menos de 8 dp da borda física.

### 5.3 Telas auxiliares

- **Início/Projetos:** grade de cartões de mapa (miniatura = foto PNG do mapa,
  nome, data, tamanho), botão primário "Novo mapa", importar pacote. Fundo
  `bg/app`, cartões `bg/panel`, raio 8 dp. Sem banner, sem ilustração chamativa.
- **Exportar:** folha/modal central com 3 opções explicadas em uma linha cada
  (Pacote do projeto .json / Script Lua p/ Rustudio / Foto PNG), o que vai em
  cada uma, e botão primário. Aviso honesto do que precisa de ajuste manual.
- **Configurações:** lista simples (tema, qualidade gráfica, snap padrão,
  tamanho da UI 100/115/130%). Sem tela "sobre" decorativa além de versão/créditos.

---

## 6. Componentes

### 6.1 Medidas base

| Item | Valor |
|---|---|
| Grade de espaçamento | 8 dp (4 dp detalhe fino) |
| Alvo de toque mínimo | 48×48 dp, ≥ 8 dp entre alvos |
| Altura de botão/linha de lista | 48 dp (celular) / 36 dp (mouse, tela maior) |
| Padding interno de painel | 12 dp lateral, 8 dp vertical entre grupos |
| Raio de canto | 6 dp controles · 8 dp painéis/cartões · 12 dp folha/modal |
| Borda | 1 dp `border/subtle` (painel) / `border/control` (campo) |
| Ícone | 24 dp dentro de alvo de 48 dp; traço 1.8 dp, cantos levemente arredondados |
| Sombra | só em folha/modal flutuante: deslocamento Y 4, blur 16, preto 35% |

### 6.2 Botões

- **Primário** (Play, Exportar, Novo mapa, confirmar): fundo `#3E6E99`
  (acento um degrau mais escuro), texto `#F4F8FC` — contraste ≥ 4.5:1.
  O `accent` claro (`#5B8DB8`) fica para foco, aba ativa e preenchimento de
  slider, onde o requisito é 3:1 de componente.
- **Secundário:** fundo `bg/control`, texto `text/primary`, borda `border/control`.
- **Fantasma/ícone:** sem fundo em repouso; hover `bg/control-hover`.
- **Destrutivo:** texto `danger` em botão secundário; fundo `danger` só na
  confirmação final de apagar.
- Estados: pressionado escurece um degrau; desativado = 40% de opacidade,
  sem responder a toque; foco (teclado/mouse) = contorno 2 dp `accent`.

### 6.3 Sliders e campos numéricos

- Slider: trilho 4 dp `bg/control`, trecho preenchido `accent`, alça 20 dp
  (alvo de toque 48 dp de altura na faixa do slider), valor numérico à direita
  em campo editável. Arrastar fino: segurar e mover devagar reduz a velocidade
  (precisão), como nos editores profissionais.
- Campo numérico: fundo `bg/control`, borda `border/control`, raio 6 dp,
  texto tabular alinhado à direita, unidade discreta (`m`, `°`, `×`) em
  `text/muted`. Tocar abre teclado numérico do sistema; confirmar aplica,
  cancelar volta. Arrastar verticalmente sobre o campo ajusta o valor
  (scrubbing, padrão Blender/Unity) — bônus, não requisito.
- Grupo X/Y/Z: três campos lado a lado, rótulo X/Y/Z nas cores de eixo (§3.4).
- Botões de escala rápida 0.5×/1×/2×/4×: segmentado (grupo de botões colados
  com divisória de 1 dp), ativo com `bg/selected`.

### 6.4 Listas, árvore (Explorer) e abas

- Linha de 48 dp (celular), recuo de 16 dp por nível, seta de expandir 24 dp
  com alvo de 48 dp, ícone do tipo de objeto 20 dp, nome 13 sp.
- Selecionado: fundo `bg/selected` + nome Medium + marcador âmbar de 3 dp à
  esquerda (mesma cor do contorno no 3D). Oculto no editor: nome em
  `text/muted` + ícone de olho cortado. Bloqueado: ícone de cadeado discreto.
- Busca no topo do Explorer filtra por nome (essencial com centenas de objetos).
- Ações da linha (renomear, duplicar, apagar, agrupar): toque longo ou botão
  `⋯` na linha selecionada abre menu contextual — nunca fileira de íconezinhos
  em toda linha.
- Abas (Explorer/Propriedades em tela maior; categorias da paleta): texto
  13 Medium, ativa com sublinhado 2 dp `accent` + texto `text/primary`,
  inativa `text/muted`. Sem fundo colorido em aba.

### 6.5 Gizmos de transformação

- Mover: 3 setas (X/Y/Z nas cores de eixo), haste 2.5 dp, ponta cônica,
  quadradinhos de plano (XY/XZ/YZ) semitransparentes. Girar: 3 anéis.
  Escalar: 3 hastes com cubo na ponta + cubo central para escala uniforme.
- Tamanho do gizmo **constante na tela** (~110 dp de raio), independente do
  zoom. Alças com alvo de toque generoso (≥ 40 dp de área de captura ao redor
  da haste/ponta) — dedo não é cursor.
- Alça em uso: clareia + valor ao vivo em etiqueta flutuante junto ao dedo
  (`X: 12.5 m`), sem cobrir o objeto. Snap à grade quando ativo (passo
  configurável 0.5/1/2/4 m), com leve "encaixe" visual.
- Objeto selecionado: contorno âmbar `selection` de 2 dp + caixa envolvente
  fina `border/control`. Sem brilho, sem pulso animado.

### 6.6 Pincel de terreno/pintura

- Anel no terreno seguindo o dedo: círculo do raio + círculo interno do núcleo
  (falloff), linha 1.5 dp branca 80% com sombra sutil para ler sobre qualquer
  material. Centro marcado com ponto de 4 dp.
- Enquanto pinta/esculpe, a faixa contextual mostra raio/força e o material
  atual; soltar o dedo fecha o passo de desfazer e salva (autosave).
- Dois dedos = câmera (pinça/orbitar) mesmo no meio do modo pincel; um dedo
  pinta. Nunca pintar e orbitar com o mesmo gesto.

### 6.7 Play (passear/testar)

- Entrar no Play esconde painéis e ferramentas; sobra: joystick virtual
  inferior esquerdo (base 120 dp, círculo `bg/panel` 55% opaco, alça 52 dp),
  botão Pular inferior direito (64 dp), botão Parar no topo direito.
  Visual neutro, sem cor de jogo. Arrastar no resto da tela olha ao redor.
- Sair do Play volta exatamente ao estado do editor (câmera, seleção, modo).

### 6.8 Ícones — Tabler Icons (GitHub, SVG + PNG, MIT)

Direção do Joao: usar ícones de repositório do GitHub, SVG e PNG.
Conjuntos avaliados:

| Conjunto | Repo | Licença | SVG/PNG | Avaliação |
|---|---|---|---|---|
| **Tabler Icons** | github.com/tabler/tabler-icons | **MIT** | SVG outline+filled e pacote PNG oficial | **Escolhido**: 7.000+ ícones, grade 24, traço 2, e ícones específicos de editor 3D (`gizmo`, `transform`, `axis-x/y`, `rotate-3d`, `texture`, `box-model`) que os outros não têm |
| Lucide | github.com/lucide-icons/lucide | ISC (+ MIT nos derivados do Feather) | SVG; PNG só via exportação | Excelente e limpo, mas dois avisos de licença e menos ícones de editor |
| Phosphor | github.com/phosphor-icons/core | MIT | SVG em 6 pesos; PNG via site | Pesos variados são ótimos, mas grade 256 e estilo mais "redondo" |
| Material Symbols | github.com/google/material-design-icons | Apache 2.0 | SVG + PNG oficiais | Completo, mas visual "Google/Android" reconhecível demais para uma engine própria |

**Escolha: Tabler Icons** — https://github.com/tabler/tabler-icons, licença
**MIT**, uso comercial/publicado permitido. Única obrigação: manter o aviso de
copyright e o texto da licença junto das cópias (arquivo
`assets/icons/LICENSE-tabler-icons.txt` + menção na tela Sobre/créditos;
crédito visível na interface não é exigido pela MIT).

Os arquivos já estão no projeto em `assets/icons/` (97 SVGs originais —
90 outline + 7 filled — e PNGs 96/48 px gerados na cor do tema escuro),
baixados do commit `62682a5` (2026-12-19). URL direta de qualquer outro
ícone do conjunto:
`https://raw.githubusercontent.com/tabler/tabler-icons/main/icons/outline/<nome>.svg`

Uso: ícone de 24 dp dentro de alvo de toque de 48 dp, tingido com
`text/secondary` em repouso e `text/primary` quando ativo (o SVG usa
`currentColor`). Variante `filled` só para estado ligado/destaque pontual
(ex.: Play, spawn, luz). Sem emoji como ícone, sem baixar de CDN em runtime.

**Mapeamento ação → ícone (nome exato no Tabler):**

| Ação / lugar | Ícone |
|---|---|
| Menu do projeto | `menu-2` |
| Desfazer / Refazer | `arrow-back-up` / `arrow-forward-up` |
| Play / Parar | `player-play` (filled no botão primário) / `player-stop` |
| Exportar / Importar | `file-export` / `file-import` |
| Salvar / Abrir projeto | `device-floppy` / `folder-open` |
| Buscar / Fechar / Mais ações | `search` / `x` / `dots` |
| Adicionar | `plus` |
| Configurações / Ajuda | `settings` / `help` |
| Modo Objetos | `cube` |
| Modo Terreno | `mountain` |
| Modo Pintura | `brush` |
| Modo Ambiente | `sun` |
| Selecionar | `pointer` |
| Câmera (arrastar vista) | `hand-stop` |
| Mover (gizmo) | `arrows-move` |
| Girar (gizmo) | `rotate-3d` |
| Escalar (gizmo) | `resize` |
| Transformação (seção) | `transform` |
| Gizmo (referência) | `gizmo` |
| Eixos X / Y | `axis-x` / `axis-y` |
| Toolbox | `box` |
| Adicionar objeto/Part | `cube-plus` |
| Modelo/asset importado | `box-model` |
| Agrupar (Model) | `box-multiple` |
| Camadas/níveis | `stack-2` |
| Pintar material | `paint` |
| Paleta de materiais | `palette` |
| Amostra de cor/material | `color-swatch` |
| Textura | `texture` |
| Apagar pintura/achatar (borracha) | `eraser` |
| Esculpir | `shovel` |
| Explorer | `list-tree` |
| Propriedades | `adjustments-horizontal` |
| Hora do dia / noite | `sun` / `moon` |
| Clima: nublado / chuva / neve / névoa | `cloud` / `cloud-rain` / `cloud-snow` / `cloud-fog` |
| Vulcão/lava | `flame` |
| Água | `droplet` |
| Brilho / contraste (pós) | `brightness` / `contrast` |
| Duplicar / Apagar / Renomear | `copy` / `trash` / `pencil` |
| Mostrar / ocultar objeto | `eye` / `eye-off` |
| Bloquear / desbloquear | `lock` / `lock-open` |
| Grade / snap (ímã) | `grid-dots` / `magnet` |
| Foto do mapa / imagem-textura | `camera` / `photo` |
| Bússola/orientação / zoom / enquadrar | `compass` / `zoom-in` / `focus-2` |
| Árvore / planta / muda | `tree` / `plant-2` / `seedling` |
| Casa / chalé | `home` / `building-cottage` |
| Parede / escada-rampa / cerca / estrada | `wall` / `stairs` / `fence` / `road` |
| Ponte / torre / castelo | `building-bridge` / `tower` / `building-castle` |
| Spawn | `flag` (filled no mapa) |
| Luz | `bulb` (filled quando ligada) |
| Cristal | `diamond` |
| Barril | `barrel` |
| Caixa/pacote | `package` |
| Mundo/mapa | `world` |
| Expandir/recolher árvore | `chevron-right` / `chevron-down` |
| Pular (Play) | `arrow-up` |
| Andar (Play) / controle | `walk` / `device-gamepad-2` |
| Formas: cone / cilindro / esfera / prisma | `cone` / `cylinder` / `cube-3d-sphere` / `prism` |

---

## 7. Fluxos principais (meta: poucos toques)

1. **Pintar material:** modo Pintura (1 toque) → tocar no material na paleta
   (1 toque) → arrastar no terreno. Trocar de material: 1 toque, sem sair do
   modo. Preencher mapa inteiro: botão na faixa contextual + confirmação leve
   (é desfazível, então sem modal: aplica e mostra toast com "Desfazer").
2. **Esculpir:** modo Terreno → ferramenta (levantar/abaixar/suavizar/achatar)
   → ajustar raio/força na faixa inferior → arrastar. Achatar usa a altura do
   primeiro toque como nível-alvo.
3. **Adicionar objeto:** modo Objetos → Toolbox → tocar no objeto → ele nasce
   no centro da vista, apoiado no terreno, já selecionado com gizmo de mover.
   Arrastar posiciona. Total: 3 toques até estar posicionando.
4. **Escalar:** selecionar objeto → ferramenta Escalar → arrastar alça (eixo ou
   cubo central uniforme) ou tocar 0.5×/1×/2×/4× nas Propriedades ou digitar.
   Objeto permanece apoiado no terreno ao escalar.
5. **Importar asset:** Toolbox → Importar → seletor de arquivos do Android →
   asset entra na biblioteca com miniatura e já pode ser colocado (mesmo fluxo
   do objeto pronto). Formato não aceito: mensagem clara do que aceita
   (OBJ/STL/GLB) e como converter, sem beco sem saída.
6. **Exportar:** Exportar (barra superior) → escolher formato com explicação de
   uma linha → arquivo salvo em Downloads + toast com nome do arquivo.
7. **Testar:** Play → passear com joystick → Parar → volta ao editor intacto.

Atalhos de mouse/teclado (tela maior): Q/W/E/R = selecionar/mover/girar/escalar,
Ctrl+Z/Y desfazer/refazer, Ctrl+D duplicar, Delete apagar, F enquadrar seleção,
1–4 trocar de modo. Mostrar atalho no tooltip do botão.

---

## 8. Estados, feedback e salvamento

- **Selecionado:** sempre dois sinais (fundo + peso/contorno), nunca só cor.
- **Pressionado:** resposta visual imediata (< 100 ms), um degrau mais claro.
- **Desativado:** 40% opacidade + não responde; se o usuário tocar, dica curta
  do porquê quando fizer sentido ("Selecione um objeto primeiro").
- **Toast:** inferior central, fundo `bg/panel-alt`, texto 13 sp, 2.5 s, ação
  opcional ("Desfazer"). Sem toast para sucesso óbvio (objeto adicionado já se vê).
- **Desfazer/refazer:** botões sempre visíveis na barra superior, desativados
  quando a pilha está vazia. Pilha ≥ 50 passos; pincelada = 1 passo.
- **Autosave:** salvar silencioso a cada ação concluída (debounce ~1 s);
  indicador discreto na barra de status ("Salvo ✓" em `text/muted`, some em
  2 s). Nunca modal de "deseja salvar?" ao sair — já está salvo.
- **Carregamento:** operações longas (importar asset grande, exportar) mostram
  progresso determinado quando possível; nunca tela travada sem sinal.
- **Erro:** mensagem em pt-BR claro, o que aconteceu + o que fazer, sem código
  de erro cru. Cor `danger` só no ícone/título, não fundo vermelho inteiro.

---

## 9. O que evitar (e por quê)

| Evitar | Por quê |
|---|---|
| Neon, brilho, glow, contorno luminoso | Vetado pelo Joao; satura em fundo escuro, "vibra", cansa e passa imagem de jogo, não de ferramenta |
| Gradiente em botão/painel | Editores profissionais são planos; gradiente é decoração que compete com a cena |
| Preto puro / branco puro | Halação, hierarquia achatada, contraste desconfortável em sessão longa |
| Mais de um acento de cor | Acento perde o significado de "interaja aqui"; vira festa de cor |
| Cor como único sinal de estado | Falha para daltonismo e sob luz do sol na tela do celular |
| Ícone emoji ou família misturada | Quebra a consistência; emoji muda por aparelho/versão do Android |
| Alvo de toque < 48 dp "porque coube" | Erro de toque constante; densidade se resolve com painéis/folhas, não encolhendo botão |
| Painel fixo roubando viewport no celular | Mapa é o trabalho; painel é visita |
| Animação decorativa longa | Ferramenta precisa parecer instantânea; animação só orienta (folha, troca de modo) |
| Fonte "gamer"/display | Ilegível em 13 sp e fora do tom profissional pedido |
| Modal para tudo | Interrompe o fluxo; preferir folha, toast com desfazer, edição no lugar |
| Texto abaixo de 12 sp em controle | Ilegível no celular; metadado pode ir a 11, controle não |

---

## 10. Checklist de implementação (para o agente do app C++)

- [ ] Tokens de cor dos §3.1/3.2 como constantes únicas no código (um arquivo
      de tema); nenhum hex solto espalhado pela UI.
- [ ] Tema escuro padrão + tema claro opcional com a mesma estrutura de tokens.
- [ ] Fonte Inter embutida (Regular/Medium/SemiBold) com números tabulares;
      fallback Roboto do sistema.
- [ ] Grade de 8 dp; alvos ≥ 48 dp com ≥ 8 dp entre si; raios 6/8/12 dp.
- [ ] Barra superior: menu do projeto, nome do mapa, desfazer/refazer,
      Play, Exportar. Barra de status discreta em tela maior.
- [ ] Coluna de modos (Objetos/Terreno/Pintura/Ambiente) com estado ativo
      fundo + barra de acento + rótulo.
- [ ] Celular: Toolbox/Explorer/Propriedades como folhas deslizantes com véu;
      tela maior (≥ 840 dp): painéis fixos 248/280 dp recolhíveis.
- [ ] Faixa contextual inferior por modo (pincel, snap, hora do dia etc.).
- [ ] Explorer: árvore com recuo, busca, seleção sincronizada com o 3D,
      menu contextual por toque longo/`⋯`.
- [ ] Propriedades agrupadas (Transformação/Aparência/Comportamento),
      campos X/Y/Z nas cores de eixo, valores digitáveis + slider onde cabe.
- [ ] Gizmos mover/girar/escalar com cores de eixo dessaturadas, tamanho
      constante na tela, captura de toque generosa, etiqueta de valor ao vivo.
- [ ] Contorno âmbar de seleção no 3D + marcador igual no Explorer.
- [ ] Pincel com anel de prévia (raio + núcleo), um dedo pinta/esculpe,
      dois dedos câmera; pincelada = 1 passo de desfazer.
- [ ] Paleta de materiais com miniatura real + nome, por categoria, material
      atual sempre visível; preencher tudo com toast + desfazer.
- [ ] Play: joystick neutro + pular + parar; voltar restaura o editor.
- [ ] Toasts discretos, autosave com indicador, erros em pt-BR claro.
- [ ] Ícones Tabler (§6.8) a partir de `assets/icons/` (SVG tingível +
      PNG 96/48), licença MIT incluída no app (Sobre/créditos), sem emoji,
      sem baixar nada em tempo de execução.
- [ ] Atalhos de teclado Q/W/E/R, Ctrl+Z/Y/D, Delete, F, 1–4 (mouse/teclado).
- [ ] Conferir contraste dos pares texto/fundo (≥4.5:1) e ícones (≥3:1).
- [ ] Testar em landscape de celular real: polegar alcança modos, faixa
      contextual, Play e desfazer sem trocar a pegada.

---

## 11. Fontes da pesquisa

Editores e layout:
- Roblox Studio — Explorer/Properties e anatomia da interface:
  https://trevts.com/roblox/roblox-studio-interface-explained ·
  https://edurev.in/t/478808/explorer-and-properties-panel-class-6-roblox-and-scratch
- Unity — Hierarchy, Scene view, Inspector, gizmos de transformação:
  https://docs.unity3d.com/352/Documentation/Manual/LearningtheInterface.html ·
  https://docs.unity.cn/7000.0/Documentation/Manual/class-Transform.html
- Comparação de UI de editores (Unity/Unreal/Blender/Godot) e customização:
  https://rystorm.com/blog/sensible-defaults-best-practices-tool-ui-customisation
- Blender — tema escuro, seleção laranja, eixos RGB, painéis planos e densos:
  https://designbycurio.com/learn/blender-foundation-2002 ·
  https://extensions.Blender.org/themes/dark-pro/
- Godot — docks (Scene/FileSystem/Inspector), workspaces, Play:
  https://heathmontgamedesign.github.io/godot-editor-interface.html ·
  https://tutorialscenter.com/godot/editor-tour

Toque, contraste e acessibilidade:
- Material Design — alvo de toque 48 dp, grade de 8 dp:
  https://m1.material.io/layout/metrics-keylines.html ·
  https://m1.material.io/usability/accessibility.html ·
  https://support.google.com/accessibility/android/answer/7101858?hl=en-GB
- Apple HIG (44 pt) e zonas do polegar, via guias consolidados:
  https://www.skillsdirectory.com/skills/dev869-apple-hig-ux ·
  https://www.cssmates.com/touch-friendly-button-sizes-the-minimum-tap-target-dimensions-for-mobile-web-design/
- WCAG — contraste 4.5:1 texto, 3:1 componentes:
  https://www.abilityowl.dev/blog/wcag-colour-contrast ·
  https://z.tools/blog/wcag-color-contrast-explained

Terreno/pintura:
- Fluxo ferramenta → raio/força → arrastar, paleta de materiais, opacidade da
  pintura, pincelada = desfazer:
  https://play.galatrix.com/editor/docs/guide/terrain ·
  https://www.jackdaweditor.com/book/user-guide/terrain ·
  https://raw.githubusercontent.com/OpenRootdev/terrain-editor/main/docs/REFERENCE.md

Ícones (comparação de licença/formato):
- Tabler Icons (MIT, SVG outline+filled, pacote PNG oficial) — escolhido:
  https://github.com/tabler/tabler-icons
- Lucide (ISC + MIT Feather): https://github.com/lucide-icons/lucide
- Phosphor (MIT, 6 pesos): https://better-design.com/blog/phosphor-icons
- Material Symbols (Apache 2.0, SVG/PNG):
  https://github.com/google/material-design-icons ·
  https://developers.google.com/fonts/docs/material_symbols

Tema escuro profissional:
- Cinzas-carvão, profundidade por degraus, acento único dessaturado, sem
  preto/branco puro:
  https://pastelpal.com/blog/dark-mode-colors ·
  https://design.airframeacademy.app/reference/dark-mode-design ·
  https://github.com/yashrao2607/fileviewer.dev/blob/HEAD/pi-research-uiux-design-trends-for-developer-tools-2024-2025-s7.md
