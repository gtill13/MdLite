#include "DocumentStats.h"

#include <algorithm>

namespace mdlite {

DocumentStats computeDocumentStats(const QString &text)
{
    DocumentStats stats;
    if (text.isEmpty())
        return stats;

    stats.characters = text.size();

    // Linhas: uma quebra final não cria uma linha fantasma ("a\n" == 1 linha).
    int lines = text.count(QLatin1Char('\n'));
    if (!text.endsWith(QLatin1Char('\n')))
        ++lines;
    stats.lines = std::max(lines, 1);

    // Palavras: sequências separadas por qualquer espaço em branco.
    int words = 0;
    bool inWord = false;
    for (const QChar ch : text) {
        if (ch.isSpace()) {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++words;
        }
    }
    stats.words = words;

    if (stats.words > 0)
        stats.readingMinutes = (stats.words + kWordsPerMinute - 1) / kWordsPerMinute;

    return stats;
}

} // namespace mdlite
