/// @file tst_tplwindow.cpp
/// @brief Окно TPL Designer целиком: смена ядра в списке, окно замен, отмена.
#include <QtTest>

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>

#include <cmath>

#include "dtheme.h"
#include "lang.h"
#include "mainwindow.h"
#include "modedialog.h"
#include "samples/sample.h"
#include "theme.h"

using namespace tpl;

class TstTplWindow : public QObject
{
    Q_OBJECT

    /// Выбирает ядро с клавиатуры и в открывшемся окне нажимает кнопку `button` (пусто — «Отмена»). Возвращает текст окна.
    QString choose(MainWindow &w, Kernel k, const QString &button, const char *shot = nullptr, const QString &narrow = {})
    {
        QString text;
        bool seen = false;
        QTimer::singleShot(200, &w, [&] {
            auto *d = qobject_cast<ModeDialog *>(QApplication::activeModalWidget());
            if (!d)
                return;
            seen = true;
            if (!narrow.isEmpty())
                d->findChild<QLineEdit *>(QStringLiteral("modeNarrow"))->setText(narrow);
            text = d->findChild<QLabel *>(QStringLiteral("modeHead"))->text() + d->findChild<QLabel *>(QStringLiteral("modeText"))->text();
            if (shot && qEnvironmentVariableIsSet("TMC_SHOTS"))
                d->grab().save(qEnvironmentVariable("TMC_SHOTS") + QLatin1Char('/') + QLatin1String(shot) + QStringLiteral(".png"));
            if (button.isEmpty())
                d->reject();
            else
                QTest::mouseClick(d->findChild<QPushButton *>(button), Qt::LeftButton);
        });
        auto *box = w.findChild<QComboBox *>(QStringLiteral("kernel"));
        box->setFocus();
        QTest::keyClick(box, k == Kernel::X ? Qt::Key_Down : Qt::Key_Up);
        if (!seen)
            QTest::qWait(300);
        return text;
    }

    static Project sample(const char *id)
    {
        const samples::Sample *s = samples::find(QLatin1String(id));
        return samples::make(*s, samples::defaults(*s)).project;
    }

private slots:
    void initTestCase()
    {
        setEnglish(false);
        theme::uiFontFamily();
        qApp->setStyleSheet(dtheme::styleSheet());
    }

    void waveguide()
    {
        QString id;
        for (const samples::Sample &s : samples::all()) {
            const Project p = samples::make(s, samples::defaults(s)).project;
            const ModeSwitch m = switchMode(p);
            if (id.isEmpty() && p.kernel == Kernel::H && m.ok && m.scene == ModeScene::Waveguide)
                id = s.id;
        }
        QVERIFY(!id.isEmpty());
        MainWindow w;
        w.resize(1300, 850);
        w.setProject(sample(qPrintable(id)));
        w.show();
        const Box before = w.project().box;
        const QString text = choose(w, Kernel::X, QStringLiteral("modeConvert"), "mode_waveguide", QStringLiteral("9"));
        QVERIFY2(text.contains(QStringLiteral("MAGNETIC")), qPrintable(text));
        QCOMPARE(int(w.project().kernel), int(Kernel::X));
        QVERIFY(w.project().box.yMax != before.yMax);
        QVERIFY(std::fabs(w.project().ports[0].to - w.project().ports[0].from - 9.0) <= w.project().delta);   // целое число шагов сетки
        for (QAction *a : w.findChildren<QAction *>()) {
            if (a->shortcut() == QKeySequence(QKeySequence::Undo))
                a->trigger();
        }
        // одна отмена возвращает и чертёж, и ядро
        QCOMPARE(int(w.project().kernel), int(Kernel::H));
        QCOMPARE(w.project().box.yMax, before.yMax);
        QCOMPARE(w.findChild<QComboBox *>(QStringLiteral("kernel"))->currentIndex(), 0);

        choose(w, Kernel::X, {});                                                   // «Отмена»: ничего не изменилось
        QCOMPARE(int(w.project().kernel), int(Kernel::H));
        QCOMPARE(w.findChild<QComboBox *>(QStringLiteral("kernel"))->currentIndex(), 0);

        choose(w, Kernel::X, QStringLiteral("modeKernelOnly"));                     // чертёж прежний, ядро новое
        QCOMPARE(int(w.project().kernel), int(Kernel::X));
        QCOMPARE(w.project().box.yMax, before.yMax);
    }

    void antenna()
    {
        MainWindow w;
        w.setProject(sample("ant_horn"));
        w.show();
        const bool isH = w.project().kernel == Kernel::H;
        const QString text = choose(w, isH ? Kernel::X : Kernel::H, {}, "mode_antenna");
        QVERIFY2(text.contains(QStringLiteral("не переводит")), qPrintable(text));
        QCOMPARE(int(w.project().kernel), int(isH ? Kernel::H : Kernel::X));
    }

    void emptyTask()
    {
        MainWindow w;
        w.resetProject();
        w.show();
        QVERIFY(choose(w, Kernel::X, {}).isEmpty());                                // менять нечего — окна нет
        QCOMPARE(int(w.project().kernel), int(Kernel::X));
    }
};

QTEST_MAIN(TstTplWindow)
#include "tst_tplwindow.moc"
