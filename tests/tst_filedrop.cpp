/// @file tst_filedrop.cpp
/// @brief Перетаскивание файла в окно: накладка появляется, файл открывается, чужой отвергается.
///
/// Часть проверок (`tests`).
#include "filedrop.h"
#include "theme.h"

#include <QApplication>
#include <QDropEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <QtTest>

/// @brief Проверки перетаскивания.
class TestFileDrop : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QWidget *m_window = nullptr;
    QLineEdit *m_edit = nullptr;
    QStringList m_opened;

    /// @brief Создаёт файл и возвращает его путь.
    QString file(const char *name)
    {
        QFile f(m_dir.filePath(QLatin1String(name)));
        if (f.open(QIODevice::WriteOnly))
            f.write("1");
        return f.fileName();
    }
    /// @brief Подаёт событие перетаскивания полю ввода внутри окна.
    /// @return true — действие принято.
    bool send(QEvent::Type type, const QMimeData &data)
    {
        const QPoint at = m_edit->rect().center();
        if (type == QEvent::Drop) {
            QDropEvent e(at, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(m_edit, &e);
            return e.isAccepted() && e.dropAction() == Qt::CopyAction;
        }
        QDragEnterEvent e(at, Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(m_edit, &e);
        return e.isAccepted() && e.dropAction() == Qt::CopyAction;
    }
    void leave()
    {
        QDragLeaveEvent e;
        QApplication::sendEvent(m_edit, &e);
    }
    QWidget *overlay() const { return m_window->findChild<QWidget *>(QStringLiteral("fileDropOverlay")); }
    static void put(QMimeData &data, const QStringList &paths)
    {
        QList<QUrl> urls;
        for (const QString &p : paths)
            urls << QUrl::fromLocalFile(p);
        data.setUrls(urls);
    }
    /// @brief Сохраняет вид окна, если задана папка TMC_SHOTS.
    void shot(const char *name)
    {
        if (const QString dir = qEnvironmentVariable("TMC_SHOTS"); !dir.isEmpty())
            m_window->grab().save(dir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    }

private slots:
    void init()
    {
        m_opened.clear();
        m_window = new QWidget;
        m_window->resize(700, 420);
        auto *all = new QVBoxLayout(m_window);
        all->addWidget(m_edit = new QLineEdit);
        filedrop::Options o;
        o.suffixes = {QStringLiteral("tpl")};
        o.open = [this](const QStringList &f) { m_opened = f; };
        filedrop::install(m_window, o);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
    }
    void cleanup() { delete m_window; }

    /// @brief Файл над полем ввода: накладка видна; отпущен — открыт, в поле путь не вписан.
    void opens()
    {
        QMimeData data;
        const QString path = file("a.TPL");
        put(data, {path});
        QVERIFY(overlay() && !overlay()->isVisible());
        QVERIFY(send(QEvent::DragEnter, data));
        QVERIFY(overlay()->isVisible());
        QCOMPARE(overlay()->size(), m_window->size());
        QTest::qWait(300);
        shot("drop_over");
        const QImage first = m_window->grab().toImage();
        QTest::qWait(120);
        QVERIFY2(m_window->grab().toImage() != first, "накладка не движется");
        QVERIFY(send(QEvent::Drop, data));
        QTest::qWait(120);
        shot("drop_done");
        QTRY_COMPARE(m_opened, QStringList{path});
        QVERIFY(!overlay()->isVisible());
        QVERIFY(m_edit->text().isEmpty());
    }
    /// @brief Чужой файл не открывается; ушли — накладка погасла.
    void refuses()
    {
        QMimeData data;
        put(data, {file("b.png")});
        QVERIFY(!send(QEvent::DragEnter, data));
        QVERIFY(overlay()->isVisible());
        QTest::qWait(300);
        shot("drop_wrong");
        leave();
        QTRY_VERIFY(!overlay()->isVisible());
        send(QEvent::DragEnter, data);
        QVERIFY(!send(QEvent::Drop, data));
        QTest::qWait(500);
        QVERIFY(m_opened.isEmpty() && !overlay()->isVisible());
    }
    /// @brief Из нескольких берётся первый подходящий; переход между частями окна накладку не гасит.
    void severalAndMoves()
    {
        QMimeData data;
        const QString good = file("c.tpl");
        put(data, {file("b.png"), good, file("d.tpl")});
        send(QEvent::DragEnter, data);
        leave();
        send(QEvent::DragEnter, data);
        QTest::qWait(100);
        QVERIFY(overlay()->isVisible());
        QVERIFY(send(QEvent::Drop, data));
        QTRY_COMPARE(m_opened, QStringList{good});
    }
    /// @brief Перетаскивание текста остаётся полю ввода.
    void textIsLeftAlone()
    {
        QMimeData data;
        data.setText(QStringLiteral("abc"));
        send(QEvent::DragEnter, data);
        QVERIFY(!overlay()->isVisible());
        QVERIFY(send(QEvent::Drop, data));
        QCOMPARE(m_edit->text(), QStringLiteral("abc"));
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    theme::apply();
    TestFileDrop t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_filedrop.moc"
