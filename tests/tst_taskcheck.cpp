/// @file tst_taskcheck.cpp
/// @brief Проверка всего задания: все ошибки сразу, по одной на строку исходного файла.
///
/// Часть проверок (`tests`). Переменная `TMC_TASK_DIR` добавляет к сверке с ядром задания из своей папки.
#include "StdAfx.h"

#include <TmcRTH_Indan.h>
#include <TmcTaskCheck.h>

#include "errorhelp.h"

#include <QDirIterator>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QtTest>

// Связь библиотек с окном ядра: здесь окна нет.
void PutTrace(CString) {}
void PutTrace(const char *) {}
void PutStatistics(CString) {}
void PutStatistics(const char *) {}
void PutSinchronizFlag(BOOL, BOOL, BOOL) {}

namespace {

/// Верное задание; проверки портят отдельные строки. Номера строк — в `line()`.
const char kGood[] =
    "! задание\n"
    "#define W @ 40\n"
    "#STEP\n"
    "#PARM\n"
    " FREQ_UNIT GHz;\n LONG_UNIT mm;\n TIME_UNIT ns;\n"
    " X_MIN 0;\n X_MAX 100;\n Y_MIN 0;\n Y_MAX W;\n DELTA 1;\n TIME 0; 2;\n FREQ 9;\n"
    "#END_PARM\n"
    "#TOPOLOGY\n"
    "BLOCK 1;\nRECT_STAT 1+x; 40; 60; 0; 20;\nEND_B\n"
    "BLOCK 2;\nPOLYGON_STAT METAL;\nL 0; 0;\nL 10; 0;\nL 10; 10;\nEND_B\n"
    "#END_TOPOLOGY\n"
    "#LINK_LIST\nT 1; 0; 0;\nT 2; 5; 5;\n#END_LINK\n"
    "#OUTPUT\nFILE a;\n#END_OUTPUT\n"
    "#END_STEP\n"
    "#EOF\n";

using Edits = QList<QPair<QString, QString>>;

/// Замены «что на что» и ожидаемые ошибки «строка: часть текста».
struct Case {
    const char *name;
    Edits edits;
    QStringList errors;
};

QVector<errorhelp::Found> check(const QString &path)
{
    std::vector<TmcTaskError> raw;
    TmcCheckTask(path.toLocal8Bit().constData(), 1, raw);
    QVector<errorhelp::Message> list;
    for (const TmcTaskError &e : raw) {
        errorhelp::Message m;
        m.kind = errorhelp::Kind::Error;
        m.step = e.nStep;
        m.text = QString::fromLocal8Bit((LPCSTR)e.csText);
        m.row = e.nRow;
        m.rowEnd = e.nRowEnd;
        m.rowText = QString::fromLocal8Bit((LPCSTR)e.csRow);
        m.prepr = e.bPrepr;
        list << m;
    }
    return errorhelp::locateAll(path, list);
}

/// @brief Первая ошибка чтения задания самим ядром: все шаги, те же вызовы, что в `ReadData`.
QString kernelError(const QString &path)
{
    CTmcRTH_Indan c;
    c.SetTplFileName(CString(path.toLocal8Bit().constData()));
    const int n = c.GetNStepMax();
    for (int i = 1; i <= n && !c.IsError(); ++i) {
        c.SetStepNumber(i);
        c.ReadParamSection();
        c.ReadTopologySection();
        c.ReadLinkListSection();
        c.ReadOutputSection();
    }
    return c.IsError() ? QString::fromLocal8Bit((LPCSTR)c.GetErrorMessage()) : QString();
}

} // namespace

class TestTaskCheck : public QObject
{
    Q_OBJECT
private slots:
    void allErrors_data();
    void allErrors();
    void encodings_data();
    void encodings();
    void sameAsKernel_data();
    void sameAsKernel();
    void otherStepsAreRead_data();
    void otherStepsAreRead();
};

void TestTaskCheck::otherStepsAreRead_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("to");
    QTest::addColumn<bool>("units");        // есть ли единицы в третьем шаге
    QTest::addColumn<QString>("third");     // ошибка третьего шага; пусто — читается
    QTest::newRow("частота") << " FREQ 9;" << " FREQ 9.0.1;" << true << "";
    QTest::newRow("частота, единицы наследуются") << " FREQ 9;" << " FREQ 9.0.1;" << false << "";
    QTest::newRow("нет величины") << " DELTA 1;\n" << "" << false << "";
    QTest::newRow("нет раздела") << "#PARM\n" << "" << true << "";
    QTest::newRow("блок") << "RECT_STAT 1+x; 40;" << "RECT_STAT 1+x; 4O;" << false << "";
    QTest::newRow("вывод") << "FILE a;" << "FILLE a;" << false << "";
    QTest::newRow("единица, есть в шаге") << "LONG_UNIT mm;" << "LONG_UNIT nn;" << true << "";
    QTest::newRow("единица, наследуется") << "LONG_UNIT mm;" << "LONG_UNIT nn;" << false << "{LONG_UNIT nn;} in step 2 is wrong";
    QTest::newRow("опечатка в слове, есть в шаге") << "LONG_UNIT mm;" << "LONG_UNI mm;" << true << "";
    QTest::newRow("опечатка в слове, наследуется") << "LONG_UNIT mm;" << "LONG_UNI mm;" << false << "{LONG_UNI mm;} in step 2 is wrong";
    QTest::newRow("нет раздела, наследуется") << "#PARM\n" << "" << false << "in step 2 is wrong";
}

/// Ошибка во втором шаге: первый и третий читаются, как будто её нет.
void TestTaskCheck::otherStepsAreRead()
{
    QFETCH(const QString, from);
    QFETCH(const QString, to);
    QFETCH(const bool, units);
    QFETCH(const QString, third);
    const QString good = QString::fromUtf8(kGood);
    const QString head = good.section("#STEP", 0, 0);
    const QString all = QStringLiteral(" ANGLE_UNIT gradus;\n FREQ_UNIT GHz;\n");
    QString step = "#STEP" + good.section("#STEP", 1).section("#EOF", 0, 0);
    step.replace(" FREQ_UNIT GHz;\n", all);
    QString last = step;
    if (!units)
        last.remove(all + " LONG_UNIT mm;\n TIME_UNIT ns;\n");
    last.replace("FREQ 9;", "FREQ 8;");
    QCOMPARE(step.count(from), 1);
    QString bad = step;
    bad.replace(from, to);
    QTemporaryDir dir;
    QFile f(dir.filePath("t.tpl"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write((head + step + bad + last + "#EOF\n").toUtf8());
    f.close();

    for (int n = 1; n <= 3; ++n) {
        CTmcRTH_Indan c;
        c.SetTplFileName(CString(f.fileName().toLocal8Bit().constData()));
        QCOMPARE(c.GetNStepMax(), 3);
        c.SetStepNumber(n);
        c.ReadParamSection();
        c.ReadTopologySection();
        c.ReadLinkListSection();
        c.ReadOutputSection();
        const QByteArray e((LPCSTR)c.GetErrorMessage());
        if (n == 1)
            QVERIFY2(!c.IsError(), e.constData());
        if (n == 2)
            QVERIFY(c.IsError());
        if (n == 3 && !third.isEmpty())
            QVERIFY2(c.IsError() && e.contains(third.toUtf8()), e.constData());
        if (n == 3 && third.isEmpty()) {
            QVERIFY2(!c.IsError(), e.constData());
            QCOMPARE(c.GetParam().rFreq, 8e9);
            QCOMPARE(c.GetParam().rXmaxUser, 0.1);
            QCOMPARE(c.dGetDelta(), 0.001);
        }
    }
    // Расчёт с третьего шага: ошибка второго в список не входит.
    std::vector<TmcTaskError> raw;
    TmcCheckTask(f.fileName().toLocal8Bit().constData(), 3, raw);
    QCOMPARE(raw.size(), size_t(0));
}

void TestTaskCheck::encodings_data()
{
    QTest::addColumn<QString>("folder");
    QTest::addColumn<QByteArray>("mark");
    QTest::addColumn<bool>("old");
    for (const char *folder : { "plain", "Задача", "天线", "Größe" }) {
        QTest::addRow("%s, UTF-8", folder) << QString::fromUtf8(folder) << QByteArray() << false;
        QTest::addRow("%s, UTF-8 с меткой", folder) << QString::fromUtf8(folder) << QByteArray("\xEF\xBB\xBF") << false;
        QTest::addRow("%s, CP1251", folder) << QString::fromUtf8(folder) << QByteArray() << true;
    }
}

/// Задание и вставка с русскими именами: UTF-8 и прежняя CP1251 читаются одинаково, папка — любая.
void TestTaskCheck::encodings()
{
    QFETCH(const QString, folder);
    QFETCH(const QByteArray, mark);
    QFETCH(const bool, old);
    QTemporaryDir dir;
    const QDir d(dir.filePath(folder));
    QVERIFY(d.mkpath("."));
    const auto bytes = [&](const QString &s) {
        if (!old)
            return mark + s.toUtf8();
        QByteArray b;
        for (const QChar c : s)
            b += c.unicode() < 0x80 ? char(c.unicode()) : char(c.unicode() - 0x0410 + 0xC0);
        return b;
    };
    const auto write = [&](const QString &name, const QString &text) {
        QFile f(d.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write(bytes(text)) > 0;
    };
    QString text = QString::fromUtf8(kGood);
    text.replace("#define W @ 40\n", QStringLiteral("#include размеры.h\n"));
    QVERIFY(write(QStringLiteral("размеры.h"), QStringLiteral("! ширина\n#define W @ 40\n")));
    QVERIFY(write(QStringLiteral("задание.tpl"), text));
    const QString path = d.filePath(QStringLiteral("задание.tpl"));
    QCOMPARE(kernelError(path), QString());
    QCOMPARE(check(path).size(), 0);
    // Русский текст в сообщении об ошибке читается.
    QVERIFY(write(QStringLiteral("задание.tpl"), text.replace("размеры.h", "другие.h")));
    const auto found = check(path);
    QVERIFY(!found.isEmpty());
    QVERIFY2(found[0].message.text.contains(QStringLiteral("другие.h")), qPrintable(found[0].message.text));
    QCOMPARE(found[0].place.line, 2);
}

void TestTaskCheck::allErrors_data()
{
    QTest::addColumn<Edits>("edits");
    QTest::addColumn<QStringList>("errors");
    const QList<Case> cases = {
        { "верное", {}, {} },
        { "параметры", { { "X_MAX 100;", "X_MAX 100" }, { "DELTA 1;", "DELTAA 1;" } },
          { "9:Missing separator", "12:Unknown keyword {DELTAA" } },
        { "формула", { { "1+x;", "1+*x;" } }, { "18:abnormal expression" } },
        { "формула и вершина", { { "1+x;", "1+(x;" }, { "L 10; 0;", "L 10 0;" }, { "L 10; 10;", "L 10; 1O;" } },
          { "18:Missing separator", "23:Missing separator", "24:abnormal function" } },
        { "повтор номера", { { "BLOCK 2;", "BLOCK 1;" } }, { "20:Dublicated BLOCK", "29:absent in #TOPOLOGY" } },
        { "следствия не показываются", { { "BLOCK 2;", "BLOCK 2" } }, { "20:must be BLOCK" } },
        { "блок не размещён", { { "T 2; 5; 5;\n", "" } }, { "20:absent in #LINK_LIST" } },
        { "нет конца раздела", { { "#END_PARM\n", "" }, { "FILE a;", "FILLE a;" } }, { "4:Missing", "31:FILLE" } },
        { "нет раздела", { { "#OUTPUT\nFILE a;\n#END_OUTPUT\n", "" } }, { "3:Missing section #OUTPUT" } },
        { "ошибка в макросе — один раз",
          { { "#define W @ 40", "#define W @ 40\n#define B n; @ RECT_STAT 1+*x; 40; 60; 0; n;" },
            { "RECT_STAT 1+x; 40; 60; 0; 20;", "B 20;" } },
          { "3:abnormal expression" } },
        { "препроцессор", { { "#define W @ 40", "#include no1.h\n#include no2.h\n#define W @ 40\n#define W @ 41" } },
          { "2:can't open include file", "3:can't open include file", "5:Redefined W" } },
    };
    for (const Case &c : cases)
        QTest::newRow(c.name) << c.edits << c.errors;
}

void TestTaskCheck::allErrors()
{
    QFETCH(const Edits, edits);
    QFETCH(const QStringList, errors);
    QTemporaryDir dir;
    QString text = QString::fromUtf8(kGood);
    for (const auto &e : edits) {
        QCOMPARE(text.count(e.first), 1);
        text.replace(e.first, e.second);
    }
    const QString path = dir.filePath("t.tpl");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text.toUtf8());
    f.close();
    const auto found = check(path);
    QStringList got;
    for (const auto &e : found)
        got << QString::number(e.place.line) + QLatin1Char(':') + e.message.text;
    const QByteArray all = got.join(QLatin1Char('\n')).toUtf8();
    QVERIFY2(got.size() == errors.size(), all.constData());
    for (int i = 0; i < got.size(); ++i)
        QVERIFY2(got[i].startsWith(errors[i].section(QLatin1Char(':'), 0, 0) + QLatin1Char(':'))
                     && got[i].contains(errors[i].section(QLatin1Char(':'), 1)), all.constData());
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 1);    // временный файл убран
}

void TestTaskCheck::sameAsKernel_data()
{
    QTest::addColumn<QString>("path");
    for (const QString &root : { QStringLiteral(TMC_TEST_DATA), qEnvironmentVariable("TMC_TASK_DIR") }) {
        if (root.isEmpty())
            continue;
        QDirIterator it(root, { "*.tpl" }, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString p = it.next();
            QTest::newRow(QDir(root).relativeFilePath(p).toUtf8().constData()) << p;
        }
    }
}

void TestTaskCheck::sameAsKernel()
{
    QFETCH(const QString, path);
    const QString kernel = kernelError(path);
    QElapsedTimer t;
    t.start();
    const auto found = check(path);
    const qint64 ms = t.elapsed();
    QStringList got;
    for (const auto &e : found)
        got << QString::number(e.place.line) + QLatin1Char(':') + e.message.text.left(200);
    if (ms > 1000)
        qWarning("%lld ms", ms);
    if (!found.isEmpty())
        qWarning("KERNEL: %s\nCHECK:\n%s", kernel.toUtf8().constData(), got.join(QLatin1Char('\n')).toUtf8().constData());
    // Формулы ядро проверяет позже, при загрузке блоков: их нет в ошибке чтения.
    const bool formula = !got.isEmpty() && got.first().contains(QLatin1String("; r="));
    QVERIFY2(kernel.isEmpty() == found.isEmpty() || formula, kernel.toUtf8().constData());
}

QTEST_GUILESS_MAIN(TestTaskCheck)
#include "tst_taskcheck.moc"
