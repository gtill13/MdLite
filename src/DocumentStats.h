#pragma once

#include <QString>

namespace mdlite {

// Estimativa conservadora de velocidade de leitura (palavras por minuto).
inline constexpr int kWordsPerMinute = 200;

struct DocumentStats {
    int words = 0;
    int lines = 0;
    int characters = 0; // incluindo espaços e quebras de linha
    int readingMinutes = 0; // teto de words / kWordsPerMinute; 0 se vazio
};

DocumentStats computeDocumentStats(const QString &text);

} // namespace mdlite
