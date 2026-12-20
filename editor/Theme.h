// MAPFORGE — tema da interface do editor (módulo isolado).
// Direção do Joao: UI/UX profissional de ferramenta de trabalho
// (referência Roblox Studio/Rustudio, Blender, Unity Editor), nada de neon.
// Todas as cores, medidas e espaçamentos da UI vivem aqui para aplicar a
// especificação de UI/UX sem mexer na lógica do editor.
#pragma once
#include "../engine/Math.h"

namespace mf {
namespace tema {

// Paleta neutra profissional (cinzas de editor, acento azul discreto)
inline Color fundoPainel()    { return {0.137f, 0.141f, 0.149f, 1.0f}; }
inline Color fundoPainel2()   { return {0.173f, 0.173f, 0.180f, 1.0f}; }
inline Color fundoBotao()     { return {0.200f, 0.200f, 0.212f, 1.0f}; }
inline Color fundoBotaoHover(){ return {0.227f, 0.227f, 0.239f, 1.0f}; }
inline Color fundoCampo()     { return {0.118f, 0.118f, 0.125f, 1.0f}; }
inline Color borda()          { return {0.290f, 0.294f, 0.310f, 1.0f}; }
inline Color texto()          { return {0.925f, 0.925f, 0.933f, 1.0f}; }
inline Color textoFraco()     { return {0.722f, 0.722f, 0.737f, 1.0f}; }
inline Color acento()         { return {0.357f, 0.553f, 0.722f, 1.0f}; } // azul de seleção
inline Color acentoTexto()    { return {0.957f, 0.973f, 0.988f, 1.0f}; }
inline Color fundoSelecionado(){ return {0.180f, 0.259f, 0.345f, 1.0f}; }
inline Color primario()       { return {0.243f, 0.431f, 0.600f, 1.0f}; }
inline Color eixoX()          { return {0.761f, 0.369f, 0.369f, 1.0f}; }
inline Color eixoY()          { return {0.435f, 0.635f, 0.529f, 1.0f}; }
inline Color eixoZ()          { return {0.357f, 0.553f, 0.722f, 1.0f}; }
inline Color perigo()         { return {0.761f, 0.369f, 0.369f, 1.0f}; }
inline Color sucesso()        { return {0.435f, 0.635f, 0.529f, 1.0f}; }
inline Color selecao3d()      { return {0.851f, 0.557f, 0.290f, 1.0f}; }

// Medidas em unidades LÓGICAS de UI (base 720p de altura). O Renderer
// multiplica tudo pela escala da tela (altura/720), então num celular
// 2400x1080 a UI desenha 1.5x maior e os painéis ganham largura real.
inline float alturaBarraTopo()  { return 54.0f; }
inline float larguraColunaModos(){ return 74.0f; }
inline float larguraPainelPadrao(){ return 348.0f; }
inline float larguraPainelMin() { return 224.0f; }
inline float larguraPainelMax() { return 560.0f; }
inline float alturaBotao()      { return 42.0f; }
inline float alturaItemLista()  { return 38.0f; }
inline float raioCanto()        { return 6.0f; }
inline float espacamento()      { return 8.0f; }
inline float tamanhoFonte()     { return 15.0f; }  // altura da caixa da fonte
inline float tamanhoFonteTitulo(){ return 16.5f; }
inline float tamanhoFontePequena(){ return 12.5f; }

} // namespace tema
} // namespace mf
