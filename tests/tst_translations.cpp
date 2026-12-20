// Таблица перевода интерфейса: строение файла, вставки, номер версии.
/// @file tst_translations.cpp
/// @brief Проверки таблицы `src/resources/i18n/ui_strings.tsv`.
///
/// Часть проверок (`tests`).
#include <QFile>
#include <QRegularExpression>
#include <QtTest>

#include <algorithm>

namespace {

/// @brief Строка таблицы: английский текст и русский перевод.
struct Row {
    int line;    ///< Номер строки файла, с 1.
    QString en;  ///< Английский текст.
    QString ru;  ///< Русский текст.
};

/// @brief Читает строки файла перевода.
/// @return Строки без знаков конца; пусто — файл не открылся.
QStringList fileLines()
{
    QFile f(QStringLiteral(TMC_UI_STRINGS));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
    for (QString &line : lines) {
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
    }
    return lines;
}

/// @brief Выбирает строки с переводом.
/// @return Все строки, кроме пустых и комментариев.
QList<Row> rows()
{
    QList<Row> found;
    const QStringList lines = fileLines();
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].isEmpty() || lines[i].startsWith(QLatin1Char('#')))
            continue;
        const QStringList col = lines[i].split(QLatin1Char('\t'));
        found.append({i + 1, col.value(0), col.value(1)});
    }
    return found;
}

/// @brief Находит вставки (`%1`, `%d`, `%s` …) текста.
/// @param[in] text  текст
/// @return Вставки по алфавиту: порядок слов в языках разный.
QStringList placeholders(const QString &text)
{
    static const QRegularExpression re(
        QStringLiteral("%(?:[-+ #0]*[0-9]*(?:\\.[0-9]+)?(?:I64|ll|l|h)?[diuxXsfgec]|[1-9])"));
    QStringList found;
    for (auto it = re.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    std::sort(found.begin(), found.end());
    return found;
}

} // namespace

/// @brief Проверки таблицы перевода.
class TestTranslations : public QObject {
    Q_OBJECT
private slots:
    /// Раздел шаблонов начинается один раз: порядок шаблонов важен, лишняя строка сдвигает его начало.
    void templatesSectionStartsOnce()
    {
        const QStringList lines = fileLines();
        QVERIFY(!lines.isEmpty());
        QCOMPARE(std::count_if(lines.begin(), lines.end(),
                               [](const QString &l) { return l.startsWith(QLatin1String("#TEMPLATES")); }),
                 1);
    }

    /// У каждой строки есть оба текста, и вставки в них одни и те же.
    void everyRowIsComplete()
    {
        for (const Row &r : rows()) {
            QVERIFY2(!r.en.isEmpty() && !r.ru.isEmpty(), qPrintable(QStringLiteral("строка %1").arg(r.line)));
            QVERIFY2(placeholders(r.en) == placeholders(r.ru),
                     qPrintable(QStringLiteral("строка %1: вставки различаются").arg(r.line)));
        }
    }

    /// Сведения о FieldView называют версию пакета: со старым номером строка не находится и остаётся без перевода.
    void packageVersionIsCurrent()
    {
        const QRegularExpression re(QStringLiteral("TMC Suite[^<]*(?:version|версия) ([0-9]+\\.[0-9]+)"));
        int found = 0;
        for (const Row &r : rows()) {
            for (const QString &text : {r.en, r.ru}) {
                const auto m = re.match(text);
                if (!m.hasMatch())
                    continue;
                ++found;
                QCOMPARE(m.captured(1), QStringLiteral(TMC_PACKAGE_VERSION));
            }
        }
        QVERIFY(found > 0);
    }
};

QTEST_GUILESS_MAIN(TestTranslations)
#include "tst_translations.moc"
