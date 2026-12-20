# Ícones do MAPFORGE — Tabler Icons

Conjunto escolhido: **Tabler Icons** — https://github.com/tabler/tabler-icons
Licença: **MIT** (arquivo `LICENSE-tabler-icons.txt` nesta pasta).
Uso comercial/publicado permitido; a única obrigação é **manter o aviso de
copyright e o texto da licença** junto das cópias (este arquivo + a licença
cumprem isso; incluir também na tela "Sobre/créditos" do app é recomendado,
mas não é exigência da MIT). Crédito visível na interface não é obrigatório.

## Conteúdo desta pasta

- `svg/` — 97 SVGs originais do repositório (90 outline + 7 filled), grade
  24×24, traço 2, `stroke="currentColor"` (tingir em tempo de execução).
- `png-96/` e `png-48/` — PNGs gerados a partir dos SVGs acima, já na cor
  `text/primary` do tema escuro (`#ECECEE`), fundo transparente. Para o tema
  claro, regenerar com `#1C1C1E` ou tingir o SVG em runtime (preferido).
- Baixados do commit `62682a5124e8b38c14378f07d3410b9b59ecda65` (2026-12-19).
- O projeto também publica PNG oficial no pacote `@tabler/icons-png`
  (240×240), caso se prefira o arquivo oficial em vez do gerado aqui.

Mapeamento ação → ícone: ver `docs/UI-UX.md`, seção 6.8.
URL direta de qualquer ícone: `https://raw.githubusercontent.com/tabler/tabler-icons/main/icons/outline/<nome>.svg`
(variante filled: trocar `outline` por `filled`).
