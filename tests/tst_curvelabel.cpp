// Имя файла в подписи кривой: когда добавляется и когда лишнее.
/// @file tst_curvelabel.cpp
/// @brief Проверки правила `tmclabel::suffix` без окон.
///
/// Часть проверок (`tests`).
#include "curvelabel.h"

#include <QtTest>

using namespace tmclabel;

/// @brief Проверки подписи.
class TestCurveLabel : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Имя расчёта из пути.
    void base();
    /// @brief Правило по умолчанию: только при нескольких файлах.
    void several();
    /// @brief Остальные правила и кривые без файла.
    void modes();
};

void TestCurveLabel::base()
{
    QCOMPARE(baseName("C:\\a\\insert.s"), std::string("insert"));
    QCOMPARE(baseName("a/b.c/horn_3000MHz.DAT"), std::string("horn"));
    QCOMPARE(baseName("horn_3000.5mhz.dat"), std::string("horn"));
    QCOMPARE(baseName("horn_MHz.dat"), std::string("horn_MHz"));
    QCOMPARE(baseName("_300MHz.dat"), std::string("_300MHz"));
    QCOMPARE(baseName("x"), std::string("x"));
    QCOMPARE(baseName(""), std::string());
}

void TestCurveLabel::several()
{
    const std::string a = "C:\\r\\first.s", b = "C:\\r\\second.s", c = "C:\\old\\first.s";
    QCOMPARE(suffix({a, a}, a, "S11", SEVERAL), std::string());
    QCOMPARE(suffix({a, b}, a, "S11", SEVERAL), std::string(" [first]"));
    QCOMPARE(suffix({a, b}, a, "S11first", SEVERAL), std::string());     // имя уже есть
    QCOMPARE(suffix({a, b}, a, "FIRST.s", SEVERAL), std::string());
    QCOMPARE(suffix({a, c}, a, "S11", SEVERAL), std::string(" [r/first]"));
    QCOMPARE(suffix({a, c}, c, "first.s", SEVERAL), std::string(" [old/first]"));
    QCOMPARE(suffix({a, ""}, a, "S11", SEVERAL), std::string());         // выражение — не файл
    // Файлы одного многочастотного расчёта — один расчёт.
    QCOMPARE(suffix({"horn_3000MHz.DAT", "horn_3200MHz.DAT"}, "horn_3000MHz.DAT", "3GHz", SEVERAL), std::string());
    QCOMPARE(suffix({"horn_3000MHz.DAT", "lens_3000MHz.DAT"}, "horn_3000MHz.DAT", "3GHz", SEVERAL), std::string(" [horn]"));
    // Короткое имя внутри слова — случайность.
    QCOMPARE(suffix({"a.t", "b.t"}, "a.t", "Back", SEVERAL), std::string(" [a]"));
    QCOMPARE(suffix({"a.t", "b.t"}, "a.t", "A", SEVERAL), std::string());
}

void TestCurveLabel::modes()
{
    QCOMPARE(suffix({"first.s"}, "first.s", "S11", ALWAYS), std::string(" [first]"));
    QCOMPARE(suffix({"first.s", "second.s"}, "first.s", "S11", NEVER), std::string());
    QCOMPARE(suffix({"first.s", "second.s"}, "", "E21", ALWAYS), std::string());
}

QTEST_APPLESS_MAIN(TestCurveLabel)
#include "tst_curvelabel.moc"
