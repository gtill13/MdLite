# MdLite

Editor de Markdown desktop minimalista, rápido e leve para Linux — sem Electron.
Abre instantaneamente, edita arquivos `.md` locais com preview em tempo real
e segue o tema claro/escuro do sistema (Qt/KDE Plasma).

## Recursos

- Abrir, criar e salvar `.md` (`Ctrl+O`, `Ctrl+S`, `Ctrl+N`), localizar (`Ctrl+F`)
- Split view redimensionável (editor monoespaçado + preview), alternável entre
  **Editor / Split / Preview** pela barra de ferramentas ou com `Ctrl+1/2/3`
- Preview em tempo real (debounce de 150 ms, rolagem preservada ao digitar)
- Barra de status: palavras, linhas, caracteres e tempo estimado de leitura
- Indicador de alterações não salvas (`*` no título + ● na barra de status) e
  confirmação ao fechar/criar/abrir com pendências
- Destaque de sintaxe Markdown leve, arrastar-e-soltar de arquivos `.md`,
  zoom do editor (`Ctrl++` / `Ctrl+-`) e geometria da janela restaurada

## Decisões de arquitetura

Preview com **QTextBrowser + cmark-gfm** (lib C de ~400 KB): o parser converte
Markdown/GitHub Flavored Markdown para HTML nativamente, sem o Chromium do
Qt WebEngine (centenas de MB) e sem JavaScript — o `CMARK_OPT_DEFAULT` escapa
HTML puro do arquivo, então o preview nunca executa markup. Se o cmark-gfm não
estiver no sistema, um renderer embutido com a mesma interface assume (coberto
pelos testes e pelo CI). A UI usa **Qt Widgets** (não Kirigami/QML): menos
superfície, startup imediato e integração total com o tema/paleta do KDE.

## Build local

Requisitos: CMake ≥ 3.16, compilador C++17 e Qt 6 Widgets. Opcional:
`cmark-gfm` (via `pkg-config`, nome `libcmark-gfm`) para usar o parser completo.

```sh
# Arch/Manjaro
sudo pacman -S cmake qt6-base cmark-gfm gcc

# Ubuntu/Debian
sudo apt install cmake g++ qt6-base-dev pkg-config libcmark-gfm-dev libcmark-gfm-extensions-dev

make build   # configura + compila em build/
make run     # build + executa (make run FILE=nota.md abre um arquivo)
make test    # compila e roda os testes (CTest, offscreen)
```

Ou manualmente: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`.

## Flatpak

Requer `flatpak` e `flatpak-builder` com o repositório Flathub configurado.

```sh
make flatpak-build   # usa org.kde.Platform/Sdk e compila o cmark-gfm do fonte
flatpak run io.github.gtill13.MdLite
# ou pelo Makefile: make flatpak-run
```

## Publicar no GitHub

O app-id `io.github.gtill13.MdLite` já está configurado em todos os arquivos.
Crie um repositório vazio **MdLite** em github.com/gtill13 e envie com:

```sh
git remote add origin https://github.com/gtill13/MdLite.git
git push -u origin main
```

## Estrutura

```
src/         MainWindow (UI/ações), MarkdownRenderer, MarkdownHighlighter,
             DocumentStats, main.cpp
tests/       testes QtTest do renderer e das estatísticas
resources/   ícone SVG + .qrc
.github/     workflow de CI (build + testes, com e sem cmark-gfm)
*.desktop / *.metainfo.xml / *.yml   empacotamento (desktop + Flatpak KDE)
```

## Licença

MIT — ver `LICENSE`.
