#pragma once

#include <QString>

// Converte Markdown (CommonMark + extensões GFM) para um fragmento HTML.
//
// Com cmark-gfm disponível (MDLITE_HAVE_CMARK_GFM), usa a lib C original:
// parser completo, ~400 KB, sem JavaScript e sem o Chromium do WebEngine.
// Sem ela, um renderer embutido (mesma interface) cobre o subconjunto
// usado no dia a dia -- ver MarkdownRenderer.cpp.
class MarkdownRenderer {
public:
    static QString toHtml(const QString &markdown);

    // true quando o binário foi compilado contra o cmark-gfm do sistema.
    static bool usingCMarkGfm();
};
