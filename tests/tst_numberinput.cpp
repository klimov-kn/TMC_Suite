/// @file tst_numberinput.cpp
/// @brief Поля чисел: при любой локали Windows точка читается, запятая и посторонний текст число не меняют.
///
/// Часть проверок (`tests`). Правило — docs/standart-kodirovok-i-chisel.md.
#include "numberinput.h"

#include <QTableWidget>
#include <QtTest>

class TestNumberInput : public QObject
{
    Q_OBJECT

private slots:
    void cleanup() { QLocale::setDefault(QLocale::c()); }

    void box_data() { locales(); }
    void box()
    {
        QFETCH(QString, locale);
        QLocale::setDefault(QLocale(locale));
        QWidget w;
        tmcui::NumberBox box(&w);
        QLineEdit other(&w);
        box.setRange(-1000, 1000);
        box.setDecimals(3);
        box.setPrefix("d = ");
        box.setSuffix(" mm");
        box.setValue(7.5);
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QCOMPARE(box.text(), QString("d = 7.500 mm"));

        type(&box, "2.5");
        other.setFocus();
        QCOMPARE(box.value(), 2.5);
        // «.» цифрового блока: раскладка даёт запятую.
        box.setFocus();
        box.selectAll();
        QTest::keyClicks(&box, "2");
        QTest::sendKeyEvent(QTest::Click, &box, Qt::Key_Comma, ",", Qt::KeypadModifier);
        QTest::keyClicks(&box, "5");
        other.setFocus();
        QCOMPARE(box.value(), 2.5);
        for (const char *bad : {"2,5", "1e3", "1 000", "abc", "1,234.5", "\xD9\xA2"}) {
            type(&box, QString::fromUtf8(bad));
            QVERIFY2(box.findChild<QLineEdit *>()->property("tmcBadNumber").toBool(), bad);
            QVERIFY2(red(&box), bad);
            other.setFocus();
            QVERIFY2(box.value() == 2.5, bad);
            QCOMPARE(box.text(), QString("d = 2.500 mm"));
            QVERIFY(!box.findChild<QLineEdit *>()->property("tmcBadNumber").toBool());
            QVERIFY(!red(&box));
        }
        type(&box, " 2.75 ");
        other.setFocus();
        QCOMPARE(box.text(), QString("d = 2.750 mm"));
        type(&box, "2.5");
        other.setFocus();
        // Enter — то же, что выход из поля.
        type(&box, "3,5");
        QTest::keyClick(&box, Qt::Key_Return);
        QCOMPARE(box.value(), 2.5);
        type(&box, "-4.25");
        QTest::keyClick(&box, Qt::Key_Return);
        QCOMPARE(box.value(), -4.25);
        box.stepUp();
        type(&box, "9,9");
        other.setFocus();
        QCOMPARE(box.value(), -3.25);
    }

    void count_data() { locales(); }
    void count()
    {
        QFETCH(QString, locale);
        QLocale::setDefault(QLocale(locale));
        QWidget w;
        tmcui::CountBox box(&w);
        QLineEdit other(&w);
        box.setRange(0, 1000000);
        box.setValue(1500);
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QCOMPARE(box.text(), QString("1500"));
        for (const char *bad : {"2.5", "2,5", "1e3"}) {
            type(&box, bad);
            other.setFocus();
            QVERIFY2(box.value() == 1500, bad);
        }
        type(&box, "20000");
        other.setFocus();
        QCOMPARE(box.value(), 20000);
    }

    void line_data() { locales(); }
    void line()
    {
        QFETCH(QString, locale);
        QLocale::setDefault(QLocale(locale));
        double v = 1;
        QVERIFY(tmcui::readNumber(" 1e18 ", &v) && v == 1e18);
        for (const char *bad : {"2,5", "", "1.5 mm", "nan", "inf", "1 000", "0x10"})
            QVERIFY2(!tmcui::readNumber(bad, &v) && v == 1e18, bad);

        QWidget w;
        QLineEdit edit("0.02", &w), other(&w);
        tmcui::watchNumber(&edit);
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QStringList seen;
        connect(&edit, &QLineEdit::editingFinished, this, [&] { seen << edit.text(); });
        for (const char *bad : {"0,5", "1e", "xyz"}) {
            edit.setFocus();
            edit.selectAll();
            QTest::keyClicks(&edit, bad);
            QTest::keyClick(&edit, Qt::Key_Return);
            QCOMPARE(edit.text(), QString("0.02"));
        }
        edit.setFocus();
        edit.selectAll();
        QTest::keyClicks(&edit, "1e-3");
        other.setFocus();
        QCOMPARE(edit.text(), QString("1e-3"));
        QCOMPARE(seen.last(), QString("1e-3"));
        QVERIFY(!seen.contains("0,5"));
        // Значение поставила программа: к нему и возвращаемся.
        edit.setText("42");
        edit.setFocus();
        edit.selectAll();
        QTest::keyClicks(&edit, "4,2");
        other.setFocus();
        QCOMPARE(edit.text(), QString("42"));
    }

    void table()
    {
        QTableWidget t(1, 1);
        t.setItemDelegate(new tmcui::NumberDelegate(&t));
        t.setItem(0, 0, new QTableWidgetItem("1.5"));
        t.show();
        t.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&t));
        const auto put = [&t](const char *text) {
            t.setCurrentCell(0, 0);
            t.editItem(t.item(0, 0));
            QLineEdit *e = t.viewport()->findChild<QLineEdit *>();
            QVERIFY(e);
            e->selectAll();
            QTest::keyClicks(e, text);
            QTest::keyClick(e, Qt::Key_Return);
            QTest::qWait(10);
        };
        put("2,5");
        QCOMPARE(t.item(0, 0)->text(), QString("1.5"));
        put("2.5e3");
        QCOMPARE(t.item(0, 0)->text(), QString("2.5e3"));
    }

private:
    /// Есть ли на снимке поля красные точки: цвет проверяется такой, какой виден.
    static bool red(QWidget *w)
    {
        const QImage img = w->grab().toImage();
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) {
                const QColor c = img.pixelColor(x, y);
                if (c.red() > c.green() + 60 && c.red() > c.blue() + 60)
                    return true;
            }
        return false;
    }
    static void locales()
    {
        QTest::addColumn<QString>("locale");
        for (const char *l : {"en_US", "ru_RU", "de_DE", "de_CH", "zh_CN", "ja_JP", "ar_EG", "fa_IR"})
            QTest::newRow(l) << l;
    }
    static void type(QAbstractSpinBox *box, const QString &text)
    {
        box->setFocus();
        box->selectAll();
        if (text.at(0).unicode() < 0x80)
            QTest::keyClicks(box, text);
        else    // такой клавиши у QTest нет — как вставка из буфера
            box->findChild<QLineEdit *>()->insert(text);
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyleSheet(QStringLiteral("QDoubleSpinBox, QSpinBox, QLineEdit { color: #e8eef7; background: #0a0f18; }"));   // как тема пакета
    TestNumberInput test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_numberinput.moc"
