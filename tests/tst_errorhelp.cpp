/// @file tst_errorhelp.cpp
/// @brief Пояснения к ошибкам ядер: полнота таблицы, разбор строки состояния, формулы, место в задании.
///
/// Часть проверок (`tests`).
#include "errorhelp.h"

#include <QDirIterator>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

using namespace errorhelp;

namespace {

/// Задание с одним шагом: %1 — строки до #TMC_RT_H, %2 — блоки, %3 — строки #OUTPUT.
const char kTask[] =
    "%1#TMC_RT_H\n#STEP\n#PARM\n FREQ_UNIT GHz;\n LONG_UNIT mm;\n DELTA 3;\n X_MIN 0;\n X_MAX 198;\n#END_PARM\n"
    "#TOPOLOGY\n%2#END_TOPOLOGY\n#LINK_LIST\n T 1; 0; 0;\n T 2; 0; 0;\n#END_LINK\n#OUTPUT\n%3#END_OUTPUT\n#END_STEP\n#EOF\n";

/// @brief Литералы Format/PutErrorMessage/PutTrace из исходника, похожие на сообщения об ошибках.
QStringList messagesOf(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QString s = QString::fromUtf8(f.readAll());
    static const QRegularExpression comment(QStringLiteral("(\"(?:[^\"\\\\\\n]|\\\\.)*\")|//[^\\n]*|/\\*.*?\\*/"),
                                            QRegularExpression::DotMatchesEverythingOption);
    QString clean;
    qsizetype last = 0;
    for (auto it = comment.globalMatch(s); it.hasNext();) {
        const auto m = it.next();
        clean += s.mid(last, m.capturedStart() - last) + m.captured(1);
        last = m.capturedEnd();
    }
    clean += s.mid(last);
    static const QRegularExpression call(QStringLiteral(
        "(?:csBuf1?|cs|csW|csE|csErr|csFew|csCutoff|csOpenMsg|csError|csWarning)\\.Format\\s*\\(\\s*((?:\"(?:[^\"\\\\]|\\\\.)*\"\\s*)+)"
        "|(?:PutErrorMessage|put_error_messege|def_macro_message)\\s*\\(\\s*((?:\"(?:[^\"\\\\]|\\\\.)*\"\\s*)+)"));
    static const QRegularExpression part(QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
    QStringList out;
    for (auto it = call.globalMatch(clean); it.hasNext();) {
        const auto m = it.next();
        QString text;
        for (auto p = part.globalMatch(m.captured(1) + m.captured(2)); p.hasNext();)
            text += p.next().captured(1);
        text.replace(QLatin1String("\\\""), QLatin1String("\"")).replace(QLatin1String("\\\\"), QLatin1String("\\"));
        out << text;
    }
    return out;
}

/// @brief Подставляет вместо %d, %s, %lg правдоподобные значения.
QString filled(QString s)
{
    s.replace(QStringLiteral("%s %d is absent in %s section"), QStringLiteral("BLOCK  5 is absent in #TOPOLOGY section"));
    s.replace(QStringLiteral("Dublicated %s"), QStringLiteral("Dublicated BLOCK "));
    s.replace(QStringLiteral("dublicated %s"), QStringLiteral("dublicated BLOCK "));
    s.replace(QStringLiteral("Section %s"), QStringLiteral("Section #PARM"));
    s.replace(QRegularExpression(QStringLiteral("^Missing( +)%s$")), QStringLiteral("Missing\\1#END_STEP"));
    s.replace(QStringLiteral("Missing section %s"), QStringLiteral("Missing section #OUTPUT"));
    s.replace(QStringLiteral("Missing string at %s"), QStringLiteral("Missing string at BLOCK "));
    s.replace(QStringLiteral("lines %s x;"), QStringLiteral("lines LINE  x;"));
    s.replace(QStringLiteral("section %s isn't"), QStringLiteral("section #PARM isn't"));
    s.replace(QStringLiteral("must {%s}"), QStringLiteral("must {BLOCK }"));
    s.replace(QStringLiteral(": use %s"), QStringLiteral(": use SENSOR name; x; y;"));
    s.replace(QStringLiteral("Use %s"), QStringLiteral("Use SENSOR name; x; y;"));
    s.replace(QRegularExpression(QStringLiteral("%[-.\\d*]*l?[dugf]")), QStringLiteral("7"));
    s.replace(QRegularExpression(QStringLiteral("%[-.\\d*]*l?s")), QStringLiteral("abc"));
    return s;
}

} // namespace

/// @brief Проверки пояснений к ошибкам.
class TestErrorHelp : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    /// @brief Пишет файл во временную папку проверки.
    QString write(const QString &name, const QString &text)
    {
        const QString path = m_dir.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return {};
        f.write(text.toLatin1());
        return path;
    }

    /// @brief Ищет место и возвращает «строка:выделенный текст».
    static QString where(const QString &path, const QString &status)
    {
        const Place p = locate(path, parse(status));
        if (!p.found())
            return QStringLiteral("-");
        for (const SourceLine &l : p.context)
            if (l.number == p.line)
                return QStringLiteral("%1:%2").arg(p.line).arg(p.column < 0 ? l.text.trimmed() : l.text.mid(p.column, p.length));
        return QStringLiteral("?");
    }

private slots:
    void initTestCase() { QVERIFY(m_dir.isValid()); }

    /// Каждое сообщение исходников ядер и библиотек имеет пояснение.
    void everyMessageIsExplained()
    {
        const QString src = QStringLiteral(TMC_SRC);
        // Обычный ход расчёта и служебные заготовки, не ошибки.
        static const QRegularExpression skip(QStringLiteral(
            "^(Set block|Set node|Start step|Finish step|User cancel|Run Step|Init Block|Put Topology|Creation of|Delete |nX:|nT:|"
            "Step:|\\d* ?%d point in file|Block %d read file|Steps:|CPU|GPU %d|Model:|the wave does not propagate at|Output:|No error|Error in prepr: %s|Error ?: %s|S-matrix( \\(wideband\\))?: %s|"
            "CalculatedXYCenter|SetnType|Save n:|nTmax|dTcurrent|dDelta |nNumNode:|nBlock:|Init$|"
            "Error at step|Calculated with errors|Export to|Please enter|Incl|WARNING: %s|Report saved|%d%% |Can't write file:)"));
        QStringList unknown;
        int count = 0;
        for (const char *dir : { "kernels/PlanarRT_H", "kernels/PlanarRT_X", "libs/TMCIndan", "libs/PREPR", "viewers/Tmcrtout" }) {
            QDirIterator it(src + QLatin1Char('/') + QLatin1String(dir), QDir::Files);
            while (it.hasNext()) {
                const QString path = it.next();
                const QString name = QFileInfo(path).fileName();
                if (!name.endsWith(QLatin1String(".cpp"), Qt::CaseInsensitive) && !name.startsWith(QLatin1String("TmcGpu")))
                    continue;
                if (QLatin1String(dir) == QLatin1String("viewers/Tmcrtout")
                    && !QStringList{ "TmcSMatrix.cpp", "TmcTtoS.cpp", "TmcWideband.cpp" }.contains(name))
                    continue;
                for (const QString &raw : messagesOf(path)) {
                    if (raw.count(QRegularExpression(QStringLiteral("[A-Za-z]{3,}"))) < 2 || skip.match(raw).hasMatch())
                        continue;
                    ++count;
                    if (!explain(filled(raw)).known())
                        unknown << name + QStringLiteral(": ") + raw;
                }
            }
        }
        unknown.removeDuplicates();
        QVERIFY2(count > 250, qPrintable(QString::number(count)));
        QVERIFY2(unknown.isEmpty(), qPrintable(QStringLiteral("без пояснения:\n") + unknown.join(QLatin1Char('\n'))));
    }

    /// Пояснения короткие: окно не должно прокручиваться.
    void textsAreShort()
    {
        QFile f(QStringLiteral(TMC_SRC) + QStringLiteral("/kernels/qt_common/errorhelp_table.cpp"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString s = QString::fromUtf8(f.readAll());
        for (auto it = QRegularExpression(QStringLiteral("^  \"(.*)\",? ?\"?"), QRegularExpression::MultilineOption).globalMatch(s); it.hasNext();) {
            const QString line = it.next().captured(1);
            for (const QString &t : line.split(QStringLiteral("\", \"")))
                QVERIFY2(t.size() <= 170, qPrintable(t));
        }
    }

    void parsesStatus()
    {
        QCOMPARE(parse(QStringLiteral("Step:1;Error:no")).kind, Kind::None);
        QCOMPARE(parse(QStringLiteral("Start step 2")).kind, Kind::None);
        QCOMPARE(parse(QStringLiteral("Set block 3; points:20; Type or eps = {METAL}")).kind, Kind::None);
        QCOMPARE(parse(QStringLiteral("nT:120;Time:0.4ns")).kind, Kind::None);
        QCOMPARE(parse(QString()).kind, Kind::None);
        const Message e = parse(QStringLiteral("Step:4;Error: Missing separator ';' in {DELTA 3}"));
        QCOMPARE(e.kind, Kind::Error);
        QCOMPARE(e.step, 4);
        QCOMPARE(e.text, QStringLiteral("Error: Missing separator ';' in {DELTA 3}"));
        QCOMPARE(parse(QStringLiteral("Error at step 7 (3.6 GHz): Port block 2 has 1 nodes, need at least 3")).step, 7);
        QCOMPARE(parse(QStringLiteral("WARNING: sensor A touches a wall")).kind, Kind::Warning);
        QCOMPARE(parse(QStringLiteral("Error: not enough memory")).kind, Kind::Error);
        QCOMPARE(parse(QStringLiteral("Can't open thread for read data")).kind, Kind::Error);
    }

    void formulas_data()
    {
        QTest::addColumn<QString>("formula");
        QTest::addColumn<QString>("bad");       // выделенный кусок; пусто — формула верна
        for (const char *ok : { "1", "-1.5", "1.24e+17", "1e18", ".5", "2.", "a=3", "x*x+y*y", "2^-1", "2*-3", "sqrt(x*x+y*y)",
                                "(1+cos(r))/2", "log10(x)", "1.24e18*exp(-(x-5)^2/4)", "if(x-1)return(2);3", " ( 1 + 2 ) " })
            QTest::newRow(ok) << ok << "";
        QTest::newRow("open") << "2*(x+1" << "(";
        QTest::newRow("close") << "2*x+1)" << ")";
        QTest::newRow("comma") << "1,5*x" << ",";
        QTest::newRow("two ops") << "1+*x" << "+*";
        QTest::newRow("tail") << "1+x*" << "*";
        QTest::newRow("name") << "1+Eps2*x" << "Eps2";
        QTest::newRow("no op") << "2(x+1)" << "(";
        QTest::newRow("2x") << "3+2x" << "2x";
        QTest::newRow("function") << "sin+1" << "sin";
        QTest::newRow("empty") << "2*()" << "()";
        QTest::newRow("big E") << "1.5E9" << "E";
    }
    void formulas()
    {
        QFETCH(QString, formula);
        QFETCH(QString, bad);
        const FormulaHint h = checkFormula(formula);
        QCOMPARE(h.found(), !bad.isEmpty());
        if (h.found()) {
            QCOMPARE(formula.mid(h.pos, h.length), bad);
            QVERIFY(!h.text.isEmpty());
        }
    }

    void locatesFormula()
    {
        const QString p = write(QStringLiteral("a.tpl"), QString::fromLatin1(kTask).arg(QString(),
            " BLOCK 1;\n  RECT_STAT METAL; 0; 2*(3+1; 9; 12;  ! note\n END_B\n BLOCK 2;\n  RECT_STAT 1+*x; 5; 2; 9; 12;\n END_B\n", ""));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: Missing separator ';' in {RECT_STAT METAL;0;2*(3+1;9;12;}")), QStringLiteral("12:("));
        // Скобку ядро называет пропущенным «;» — пояснение говорит о скобке.
        const Message m = parse(QStringLiteral("Step:1;Error: Missing separator ';' in {RECT_STAT METAL;0;2*(3+1;9;12;}"));
        QVERIFY(explain(m, locate(p, m)).meaning != explain(m.text).meaning);
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: Missing separator ;")), QStringLiteral("12:("));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: In{BLOCK 2;} Xmin(5) >= Xmax(2)")), QStringLiteral("15:5; 2"));
        QCOMPARE(where(p, QStringLiteral("Step:1;In{1+*x}abnormal expression; r=1;f=0; x=1; y=0")), QStringLiteral("15:+*"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: BLOCK  2 is absent in #TOPOLOGY section")), QStringLiteral("20:T 2; 0; 0;"));
        // Другой шаг, чужой текст, неизвестное сообщение — места нет.
        QCOMPARE(where(p, QStringLiteral("Step:2;Error: In{BLOCK 2;} Xmin(5) >= Xmax(2)")), QStringLiteral("-"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: Missing separator ';' in {NOTHING 5}")), QStringLiteral("-"));
        QCOMPARE(where(p, QStringLiteral("Error: not enough memory")), QStringLiteral("-"));
    }

    void locatesThroughMacros()
    {
        // Ошибка в теле #define — показывается сам #define; ошибка в параметре вызова — вызов.
        const QString p = write(QStringLiteral("m.tpl"), QString::fromLatin1(kTask).arg(
            "#define LEN @ (10+*2)\n#define WALL a; b; @ BLOCK a; \\\\\n RECT_STAT METAL; 0; b; 0; 3; \\\\\n END_B\n",
            " BLOCK 1;\n  RECT_STAT METAL; 0; LEN; 9; 12;\n END_B\n WALL 2; 7+;\n", ""));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: In{RECT_STAT METAL;0;(10+*2);9;12;}abnormal expression{(10+*2)}")), QStringLiteral("1:+*"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: In{RECT_STAT METAL;0;7+;0;3;}abnormal expression{7+}")), QStringLiteral("18:+"));
        QVERIFY(locate(p, parse(QStringLiteral("Step:1;Error: In{RECT_STAT METAL;0;(10+*2);9;12;}abnormal expression{(10+*2)}"))).fromMacro);
    }

    void locatesPreprocessor()
    {
        const QString p = write(QStringLiteral("p.tpl"), QString::fromLatin1(kTask).arg(
            "#include none.h\n#define A @ 1\n#define A @ 2\n#define W a; b; @ RECT_STAT METAL; a; b; 0; 3;\n", " BLOCK 1;\n  W 5;\n END_B\n", ""));
        QCOMPARE(where(p, QStringLiteral("Error in prepr: can't open include file none.h")), QStringLiteral("1:#include none.h"));
        QCOMPARE(where(p, QStringLiteral("Error in prepr: Redefined A")), QStringLiteral("3:#define A @ 2"));
        QCOMPARE(where(p, QStringLiteral("Error in prepr: Fact parameters: a parameter or ';' is missing (macro W)")), QStringLiteral("16:W"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error in prepr: Fact parameter's (macro W)")), QStringLiteral("16:W"));
    }

    /// Имя файла в описании — без папок.
    void fileNameIsShort()
    {
        const Help h = explain(QStringLiteral("Error : can't open include file C:\\tasks\\new one\\no_such.h"));
        QVERIFY2(h.meaning.contains(QStringLiteral(" no_such.h")), qPrintable(h.meaning));
        QVERIFY(!h.meaning.contains(QLatin1Char('\\')));
    }

    /// Большое задание: окно должно открываться сразу.
    void bigTaskIsFast()
    {
        QString defines, blocks;
        for (int i = 0; i < 100; ++i)
            defines += QStringLiteral("#define V%1 @ %1\n").arg(i);
        for (int i = 3; i < 7000; ++i)
            blocks += QStringLiteral(" BLOCK %1;\n  RECT_STAT METAL; V%2; V%3; 9; 12;\n END_B\n").arg(i).arg(i % 50).arg(i % 50 + 1);
        const QString p = write(QStringLiteral("big.tpl"), QString::fromLatin1(kTask).arg(defines, blocks, ""));
        QElapsedTimer t;
        t.start();
        QVERIFY(where(p, QStringLiteral("Step:1;Error: In{BLOCK 6500;} Xmin(5) >= Xmax(2)")).contains(QStringLiteral("V0; V1")));
        qInfo("search, ms: %lld", t.elapsed());
        // Обычно около 0,6 с; запас — на загруженный компьютер. Ловит поиск, растущий как квадрат размера задания.
        QVERIFY2(t.elapsed() < 6000, qPrintable(QString::number(t.elapsed())));
    }

    void locatesInInclude()
    {
        write(QStringLiteral("w.h"), QStringLiteral("#define W2 @ 3*(4\n"));
        const QString p = write(QStringLiteral("i.tpl"), QString::fromLatin1(kTask).arg("#include w.h\n",
            " BLOCK 1;\n  RECT_STAT METAL; 0; W2; 9; 12;\n END_B\n", ""));
        const Place at = locate(p, parse(QStringLiteral("Step:1;Error: Missing separator ';' in {RECT_STAT METAL;0;3*(4;9;12;}")));
        QCOMPARE(QFileInfo(at.file).fileName(), QStringLiteral("w.h"));
        QCOMPARE(at.line, 1);
    }

    void locatesLines()
    {
        const QString p = write(QStringLiteral("l.tpl"), QString::fromLatin1(kTask).arg(QString(), " BLOCK 1;\n  RECT METAL; 0; 5; 9; 12;\n END_B\n",
            " FILE out;\n SMATRIX out; 5;\n SENSOR a1; 500; 0;\n"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: Unknown keyword {RECT METAL;0;5;9;12;} in BLOCK  1; use following keywords {RECT_STAT }")).section(QLatin1Char(':'), 0, 0), QStringLiteral("12"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: Section #PARM Delta(0.003) > WaveLenght(0.01)/5; make please parameter DELTA  less than 2 mm")), QStringLiteral("6:DELTA 3;"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: SMATRIX: with one frequency the window is required - SMATRIX name; 5; Tmin; Tmax; with Tmin in the steady state")), QStringLiteral("21:SMATRIX out; 5;"));
        QCOMPARE(where(p, QStringLiteral("Step:1;Error: Sensor a1 is outside the calculation area (X: 0 - 198, Y: 0 - 84)")), QStringLiteral("22:SENSOR a1; 500; 0;"));
    }
};

QTEST_GUILESS_MAIN(TestErrorHelp)
#include "tst_errorhelp.moc"
