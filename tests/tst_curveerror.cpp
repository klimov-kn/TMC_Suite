/// @file tst_curveerror.cpp
/// @brief Пояснения к ошибкам в подписях кривых: каждое сообщение вьюверов известно, состояние файла различается.
///
/// Часть проверок (`tests`).
#include "curveerror.h"

#include <QDirIterator>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

using namespace tmcerr;

namespace {

/// @brief Строки исходника, подходящие под выражение; место для подстановки (`%s`, `%d`) заменено образцом.
/// @param[in] path  файл относительно src
/// @param[in] what  выражение с одной группой — текстом литерала
QStringList literals(const QString &path, const QString &what)
{
    QFile f(QStringLiteral(TMC_SRC "/") + path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QString text = QString::fromUtf8(f.readAll());
    text.remove(QRegularExpression(QStringLiteral("//[^\\n]*")));
    QStringList out;
    for (auto it = QRegularExpression(what).globalMatch(text); it.hasNext();) {
        QString s = it.next().captured(1);
        s.replace(QLatin1String("%d"), QLatin1String("7")).replace(QLatin1String("%s"), QLatin1String("C:/a/b.DAT"));
        if (!out.contains(s))
            out << s;
    }
    return out;
}

/// @brief Заполнено ли пояснение и не осталось ли в нём незаменённых мест.
bool complete(const Report &r)
{
    return !r.title.isEmpty() && !r.meaning.isEmpty() && !r.fix.isEmpty() && !r.brief.isEmpty()
        && !(r.title + r.meaning + r.fix + r.brief).contains(QRegularExpression(QStringLiteral("%\\d")));
}

} // namespace

/// @brief Проверки пояснений к ошибкам кривых.
class TestCurveError : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Все подписи `Error_…` трёх вьюверов разобраны.
    void captionsAreKnown();
    /// @brief Все причины, которые называет чтение диаграммы, пояснены.
    void patternReasonsAreKnown();
    /// @brief Нет файла, пустой файл, файл без нужных данных.
    void fileStates();
    /// @brief Формулы и обычные подписи.
    void formulas();
};

void TestCurveError::captionsAreKnown()
{
    int seen = 0;
    for (const char *program : {"DiaNapGr", "Tmcgrout", "Tmcrtout"}) {
        const QStringList found = literals(QStringLiteral("viewers/%1/TMCGROUTDoc.cpp").arg(QLatin1String(program)),
                                           QStringLiteral("\"(Error_[^\"]{3,})\""));
        QVERIFY2(found.size() >= 2, program);
        for (const QString &caption : found) {
            const Report r = explain({0, caption, QStringLiteral("C:/no/such/b.DAT"), {}});
            QVERIFY2(isError(caption) && r.reason != Reason::Unknown && complete(r), qPrintable(caption));
            ++seen;
        }
    }
    QVERIFY(seen >= 10);
}

void TestCurveError::patternReasonsAreKnown()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("b.DAT"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write("3\n") > 0);
    f.close();
    const QStringList found = literals(QStringLiteral("viewers/DiaNapr/c2DArray.cpp"), QStringLiteral("printf\\(\\s*szError\\s*,\\s*\"([^\"]+)\""));
    QVERIFY(found.size() > 20);
    for (const QString &cause : found) {
        // Не ошибки данных: начальное значение, внутренние вызовы без имени файла и без излучателей.
        if (cause == QLatin1String("No Error") || cause.contains(QLatin1String("is NULL")) || cause.startsWith(QLatin1String("Error Number of emitter"))
            || cause.startsWith(QLatin1String("Error when set emitter")) || cause.startsWith(QLatin1String("Error when copy emitter")) || cause.startsWith(QLatin1String("Error when get emitter")) || cause.startsWith(QLatin1String("Error when open input")))
            continue;
        const Report r = explain({1, QStringLiteral("Error_when_read_b.DAT:_") + cause, path, {}});
        QVERIFY2(r.reason == Reason::Pattern && complete(r), qPrintable(cause));
        QCOMPARE(r.message, cause.trimmed());
        QVERIFY(r.title.contains(QLatin1Char('2')));
    }
    // Номер точки из сообщения виден в подписи.
    QVERIFY(brief(QStringLiteral("Error_when_read_b.DAT:_Emitter N 42 in input data file x: value is not a finite number")).contains(QLatin1String("42")));
}

void TestCurveError::fileStates()
{
    QTemporaryDir dir;
    const auto write = [&](const char *name, const QByteArray &text) {
        QFile f(dir.filePath(QLatin1String(name)));
        if (f.open(QIODevice::WriteOnly))
            f.write(text);
        return f.fileName();
    };
    const QString other = write("other.s", "1"), empty = write("empty.s", "");
    const auto reason = [](const QString &name, const QString &path) { return explain({0, QStringLiteral("Error_when_read_") + name, path, QStringLiteral("S21")}); };
    const Report absent = reason(QStringLiteral("no.s"), dir.filePath(QStringLiteral("no.s")));
    QCOMPARE(absent.reason, Reason::Absent);
    QVERIFY(absent.note.contains(QLatin1String("other.s")) && !absent.note.contains(QLatin1String("no.s,")));
    QCOMPARE(reason(QStringLiteral("empty.s"), empty).reason, Reason::Empty);
    const Report poor = reason(QStringLiteral("other.s"), other);
    QCOMPARE(poor.reason, Reason::NotFound);
    QVERIFY(poor.meaning.contains(QLatin1String("S21")));
    for (const Report &r : {absent, poor})
        QVERIFY(complete(r));
}

void TestCurveError::formulas()
{
    QVERIFY(!isError(QStringLiteral("S21 - 2 1 1 1")) && !isError(QString()));
    const Report braces = explain({0, QStringLiteral("Error_expression_double_braces_write_one_pair_{...}_{{[a.s]}}"), {}, {}});
    QCOMPARE(braces.reason, Reason::Formula);
    QVERIFY(braces.meaning.contains(QLatin1String("{{[a.s]}}")) && braces.path.isEmpty());
    const Report grid = explain({0, QStringLiteral("Error_expression_different_freq_array_{[a.s]-[b.s]}"), {}, {}});
    QCOMPARE(grid.reason, Reason::Grid);
    // Проценты в имени файла не принимаются за место подстановки.
    const Report odd = explain({0, QStringLiteral("Error_when_read_50%2.s"), QStringLiteral("C:/no/50%2.s"), QStringLiteral("S11")});
    QVERIFY(odd.meaning.contains(QLatin1String("50%2.s")));
    const Report unknown = explain({0, QStringLiteral("Error_something_new"), {}, {}});
    QCOMPARE(unknown.reason, Reason::Unknown);
    QCOMPARE(unknown.brief, QStringLiteral("Error_something_new"));
}

QTEST_GUILESS_MAIN(TestCurveError)
#include "tst_curveerror.moc"
