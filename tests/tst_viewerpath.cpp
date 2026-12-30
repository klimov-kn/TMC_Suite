// Кнопки ядра TMCROS, FieldView, TMCGROUT, TMC_DN: какая программа откроется.
/// @file tst_viewerpath.cpp
/// @brief Программа рядом с ядром важнее такой же из другой папки; выбор человека сохраняется.
///
/// Часть проверок (`tests`).
#include "viewerpath.h"

#include <QtTest>

class TestViewerPath : public QObject
{
    Q_OBJECT
private slots:
    void choice()
    {
        QTemporaryDir root;
        const auto make = [&](const QString &name) {
            QDir(root.path()).mkpath(QFileInfo(name).path());
            QFile f(root.filePath(name));
            return f.open(QIODevice::WriteOnly) ? QDir::toNativeSeparators(f.fileName()) : QString();
        };
        const QString own = make("work/tmcros.exe"), build = make("build/tmcros.exe"), mine = make("other/myviewer.exe"), dir = root.filePath("work");
        const auto pick = [&](const QString &stored) { return packageViewer(stored, dir, "tmcros.exe"); };
        QCOMPARE(pick(build), own);                                     // та же программа из папки сборки
        QCOMPARE(pick(""), own);
        QCOMPARE(pick("winword.exe"), own);
        QCOMPARE(pick(root.filePath("gone/tmcros.exe")), own);          // файла больше нет
        QCOMPARE(pick(own), QString());                                 // уже своя
#ifdef Q_OS_WIN     // в Linux регистр имени файла различается
        QCOMPARE(pick(QString(own).replace("tmcros", "TMCROS")), QString());
#endif
        QCOMPARE(pick(mine), QString());                                // другую программу выбрал человек
        QCOMPARE(packageViewer(build, root.filePath("empty"), "tmcros.exe"), QString()); // рядом с ядром ничего нет
    }
};

QTEST_APPLESS_MAIN(TestViewerPath)

#include "tst_viewerpath.moc"
