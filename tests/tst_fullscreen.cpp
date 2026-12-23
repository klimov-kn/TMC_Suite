// Полный экран: остаётся одна часть окна, выход возвращает всё как было.

#include "fullscreen.h"
#include "mapwidget.h"
#include "plotwidget.h"
#include "theme.h"

#include <QDialog>
#include <QDockWidget>
#include <QLabel>
#include <QMainWindow>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtTest>

namespace {

/// Окно с графиком, картой, таблицей и кнопками, как у программ просмотра.
struct Window : QDialog
{
    Window()
    {
        auto *all = new QVBoxLayout(this);
        auto *top = new QHBoxLayout;
        top->addWidget(caption = new QLabel("caption", this));
        all->addLayout(top);
        all->addWidget(plot = new PlotWidget(this), 3);
        all->addWidget(small = new PlotWidget(this), 1);
        all->addWidget(table = new QTableWidget(2, 2, this));
        all->addWidget(hidden = new QLabel("hidden", this));
        hidden->hide();
        PlotSeries s;
        for (int i = 0; i < 50; ++i) {
            s.x.push_back(i);
            s.y.push_back(i % 7);
        }
        plot->setSeries({s});
        small->setSeries({s});
        table->setFixedHeight(80);
        resize(700, 600);
    }
    QLabel *caption, *hidden;
    PlotWidget *plot, *small;
    QTableWidget *table;
};

} // namespace

/// @brief Проверки полного экрана.
class TestFullScreen : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        static QTemporaryDir dir;
        qputenv("APPDATA", dir.path().toLocal8Bit());
        theme::apply();
    }

    /// @brief F11 оставляет самый большой график; Esc возвращает части, поля и размер окна, а само окно не закрывает.
    void chartWindow()
    {
        Window w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QRect before = w.geometry(), chart = w.plot->geometry();
        const QMargins margins = w.layout()->contentsMargins();
        QTest::keyClick(&w, Qt::Key_F11);
        QTRY_VERIFY(w.isFullScreen());
        QTRY_COMPARE(w.plot->geometry(), w.rect());
        QVERIFY(!w.table->isVisible() && !w.small->isVisible() && !w.caption->isVisible());
        // Программа показала таблицу по новым данным — до выхода её не видно.
        w.table->show();
        QTRY_VERIFY(!w.table->isVisible());
        QTest::keyClick(&w, Qt::Key_Escape);
        QTRY_VERIFY(!w.isFullScreen());
        QVERIFY(w.isVisible());
        QVERIFY(w.table->isVisible() && w.small->isVisible() && w.caption->isVisible());
        QVERIFY(!w.hidden->isVisible());
        QCOMPARE(w.layout()->contentsMargins(), margins);
        QTRY_COMPARE(w.geometry(), before);
        QTRY_COMPARE(w.plot->geometry(), chart);
        // Вне полного экрана Esc работает как раньше: закрывает окно.
        QTest::keyClick(&w, Qt::Key_Escape);
        QVERIFY(!w.isVisible());
    }

    /// @brief Меню графика раскрывает именно этот график; кнопка в углу возвращает окно.
    void menuAndCorner()
    {
        Window w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        std::unique_ptr<QMenu> menu(w.small->createMenu(QPointF(100, 40)));
        auto *a = menu->findChild<QAction *>("fullScreen");
        QVERIFY(a);
        a->trigger();
        QTRY_COMPARE(w.small->geometry(), w.rect());
        QVERIFY(!w.plot->isVisible());
        auto *bar = w.findChild<FullScreenBar *>();
        QTRY_VERIFY(bar && bar->isVisible());
        QTRY_VERIFY(bar->geometry().right() > w.width() - 20 && bar->geometry().right() < w.width() && bar->y() < 20);
        QTest::mouseClick(bar->findChild<QToolButton *>("leaveFullScreenButton"), Qt::LeftButton);
        QTRY_VERIFY(!w.isFullScreen());
        QTRY_VERIFY(w.plot->isVisible());
        QTRY_VERIFY(!w.findChild<FullScreenBar *>());
    }

    /// @brief Закрытие в полном экране: место окна остаётся обычным.
    void closing()
    {
        Window w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QSize before = w.size();
        w.plot->toggleFullScreen();
        QTRY_VERIFY(w.isFullScreen());
        w.close();
        QVERIFY(!w.isVisible() && !w.isFullScreen());
        QTRY_COMPARE(w.size(), before);
    }

    /// @brief Главное окно: документ во весь экран без меню, панелей и строки состояния; возврат — с прежним расположением.
    void documents()
    {
        QMainWindow w;
        auto *mdi = new QMdiArea(&w);
        w.setCentralWidget(mdi);
        QMenu *view = w.menuBar()->addMenu("View");
        QToolBar *bar = w.addToolBar("bar");
        bar->setObjectName("bar");
        bar->addAction("x");
        w.statusBar()->showMessage("ready");
        QAction *a = addDocumentFullScreen(&w, mdi, view);
        w.resize(700, 500);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(!a->isEnabled());       // раскрывать нечего
        auto *one = new QLabel("one"), *two = new QLabel("two");
        QMdiSubWindow *first = mdi->addSubWindow(one), *second = mdi->addSubWindow(two);
        first->show();
        second->showNormal();
        second->setGeometry(40, 50, 300, 200);
        mdi->setActiveSubWindow(second);
        QTRY_VERIFY(a->isEnabled());
        const QSize size = w.size();
        QTest::keyClick(&w, Qt::Key_F11);
        QTRY_VERIFY(w.isFullScreen());
        QTRY_COMPARE(two->size(), w.size());
        QVERIFY(!bar->isVisible() && !w.statusBar()->isVisible() && w.menuBar()->height() <= 1);
        QVERIFY(a->isChecked());
        QTest::keyClick(&w, Qt::Key_F11);
        QTRY_VERIFY(!w.isFullScreen());
        QTRY_COMPARE(w.size(), size);
        QVERIFY(bar->isVisible() && w.statusBar()->isVisible() && w.menuBar()->height() > 5);
        QVERIFY(!second->isMaximized() && first->isVisible());
        QCOMPARE(second->geometry(), QRect(40, 50, 300, 200));
        QVERIFY(!a->isChecked());
    }

    /// @brief Esc сначала бросает начатое, потом выходит; сообщение гаснет само.
    void escapeAndToast()
    {
        Window w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        FullScreen *f = FullScreen::of(&w);
        bool busy = true;
        f->setEscape([&]() { return std::exchange(busy, false); });
        f->setActive(true);
        QTRY_VERIFY(w.isFullScreen());
        QTest::keyClick(&w, Qt::Key_Escape);
        QVERIFY(f->active() && !busy);
        showToast(&w, "message", Qt::red, 300);
        auto *toast = w.findChild<QLabel *>("toast");
        QVERIFY(toast && toast->isVisible() && w.rect().contains(toast->geometry()));
        QVERIFY(toast->height() >= toast->fontMetrics().height() + 20 && toast->width() > toast->fontMetrics().horizontalAdvance("message") + 30);
        QTRY_VERIFY(!w.findChild<QLabel *>("toast"));
        QTest::keyClick(&w, Qt::Key_Escape);
        QVERIFY(!f->active());
    }
};

QTEST_MAIN(TestFullScreen)
#include "tst_fullscreen.moc"
