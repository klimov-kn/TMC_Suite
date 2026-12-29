/// @file search.cpp
/// @brief Реализация поиска по библиотеке шаблонов.
#include "search.h"

#include <QStringList>

#include <algorithm>

namespace tpl::samples {
namespace {

QString norm(QString s) { return s.toLower().replace(QChar(0x0451), QChar(0x0435)); }

/// Слово без окончания: чем длиннее слово, тем больше можно отбросить. Слова с цифрами — как есть.
QString stem(const QString &w)
{
    if (!std::all_of(w.begin(), w.end(), [](QChar c) { return c.isLetter(); }))
        return w;
    const int n = int(w.size());
    return w.left(n >= 8 ? n - 3 : n >= 6 ? n - 2 : n == 5 ? 4 : n);
}

} // namespace

int searchScore(const QString &query, const SearchText &t)
{
    const struct { QString text; int exact, rough; } fields[] = {
        {norm(t.title), 100, 60}, {norm(t.keys), 50, 35}, {norm(t.params), 30, 20}, {norm(t.summary), 25, 15}, {norm(t.help), 8, 4}};
    int sum = 0;
    for (const QString &word : norm(query).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const QString root = stem(word);
        int best = 0;
        for (const auto &f : fields)
            best = std::max(best, f.text.contains(word) ? f.exact : f.text.contains(root) ? f.rough : 0);
        if (!best)
            return 0;
        sum += best;
    }
    return sum;
}

} // namespace tpl::samples
