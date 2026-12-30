/// @file tst_standard.cpp
/// @brief Стандарт кодировок и чисел (docs/standart-kodirovok-i-chisel.md): проверка исходников и программ.
///
/// Часть проверок (`tests`).
#include <QDirIterator>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QtTest>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

/// Запрет: что ищем, где это допустимо, чем заменить.
struct Ban {
    const char *pattern;
    const char *allowed;    ///< часть пути файлов, где это разрешено
    const char *instead;
};

const Ban kBans[] = {
    {R"(new\s+(QDoubleSpinBox|QSpinBox)\b)", "gui_common/numberinput", "tmcui::NumberBox, tmcui::CountBox"},
    {R"(replace\([^\n]*','[^\n]*'\.')", "", "tmcui::readNumber"},
    {R"(QLocale(\(\)|::system\(\)|\s+\w+;))", "gui_common/i18n/tmci18n.cpp|gui_common/numberinput.cpp", "QLocale::c()"},
    {R"(setlocale\s*\((?!LC_NUMERIC, "C"\)))", "", "setlocale(LC_NUMERIC, \"C\")"},
    {R"(\bL?_wsetlocale|std::locale\(""\))", "", "локаль «C»"},
    {R"(\bCP_OEMCP\b|\bCP_THREAD_ACP\b)", "", "CP_UTF8"},
    {R"(\bCP_ACP\b|\b1251\b)", "Include/TmcText.h|/Pl_iofor.cpp|/resource.h|/dialog_registry.cpp|core/cp1251|Include/CL/|compat/include/tmc_win32_posix", "TmcText.h, programtext.h"},
};

} // namespace

class TestStandard : public QObject
{
    Q_OBJECT

private slots:
    /// Все исходники — UTF-8, метки порядка байтов в коде нет.
    void utf8()
    {
        QStringList bad;
        int files = 0;
        for (const QString &path : sources({"*.cpp", "*.h", "*.hpp", "*.c", "*.cl", "*.txt", "*.cmake", "*.tsv", "*.qrc", "*.rc", "*.manifest", "*.sh", "*.py", "*.vert", "*.frag"})) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray b = f.readAll();
            QStringDecoder d(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
            const QString text = d.decode(b);
            Q_UNUSED(text)
            if (d.hasError() || b.startsWith("\xEF\xBB\xBF"))
                bad << path;
            ++files;
        }
        QVERIFY(files > 500);
        QVERIFY2(bad.isEmpty(), qPrintable("не UTF-8 или с меткой: " + bad.join(", ")));
    }

    void bans()
    {
        QStringList bad;
        static const QRegularExpression comment(R"(//[^\n]*|/\*.*?\*/)", QRegularExpression::DotMatchesEverythingOption);
        for (const QString &path : sources({"*.cpp", "*.h"})) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString code = QString::fromUtf8(f.readAll()).remove(comment);
            for (const Ban &ban : kBans) {
                if (*ban.allowed && path.contains(QRegularExpression(ban.allowed)))
                    continue;
                const auto m = QRegularExpression(ban.pattern).match(code);
                if (m.hasMatch())
                    bad << path + ": " + m.captured().trimmed() + " — вместо этого " + QString::fromUtf8(ban.instead);
            }
        }
        QVERIFY2(bad.isEmpty(), qPrintable("\n" + bad.join('\n')));
    }

    /// В каждой программе есть манифест с UTF-8.
    void manifest_data()
    {
        QTest::addColumn<QString>("name");
        for (const char *n : {"planarrt_h", "planarrt_x", "tmcgrout", "tmc_dn", "tmcros", "fieldview", "TplDesigner"})
            QTest::newRow(n) << n;
    }
    void manifest()
    {
#ifndef Q_OS_WIN
        QSKIP("манифест есть только у программ Windows");
#endif
        QFETCH(QString, name);
        QFile f(TMC_KERNEL_DIR "/" + name + TMC_EXE);
        if (!f.open(QIODevice::ReadOnly))
            QSKIP("программа не собрана (build/build_win.sh)");
        QVERIFY(f.readAll().contains(">UTF-8</activeCodePage>"));
    }

#ifdef _WIN32
    /// Байтовые строки — UTF-8 (проверки собраны с тем же манифестом): любые имена файлов.
    void anyFileName()
    {
        QCOMPARE(::GetACP(), UINT(CP_UTF8));
        QTemporaryDir dir;
        for (const char *name : {"Задача", "天线", "Größe", "Ω"}) {
            const QString path = dir.filePath(QString::fromUtf8(name) + ".tpl");
            FILE *out = fopen(path.toLocal8Bit().constData(), "w");
            QVERIFY2(out, name);
            fclose(out);
            QVERIFY2(QFileInfo::exists(path), name);
        }
    }
#endif

private:
    static QStringList sources(const QStringList &masks)
    {
        QStringList list;
        for (const char *dir : {TMC_ROOT "/src", TMC_ROOT "/tests", TMC_ROOT "/build"}) {
            QDirIterator it(dir, masks, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString p = it.next();
                if (!p.contains("/build/obj") && !p.endsWith("tst_standard.cpp"))
                    list << p;
            }
        }
        list << TMC_ROOT "/CMakeLists.txt";
        return list;
    }
};

QTEST_APPLESS_MAIN(TestStandard)
#include "tst_standard.moc"
