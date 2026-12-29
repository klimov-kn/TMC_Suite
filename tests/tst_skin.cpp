/// @file tst_skin.cpp
/// @brief Светлое и тёмное оформление: таблица цветов полна и обратима, окно перекрашивается в обе стороны.
///
/// Часть проверок (`tests`).
#include "colorpicker.h"
#include "fullscreen.h"
#include "skin/tmcskin.h"
#include "theme.h"

#include <QApplication>
#include <QDirIterator>
#include <QLabel>
#include <QMenu>
#include <QRegularExpression>
#include <QSettings>
#include <QSpinBox>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QtTest>

/// @brief Проверки оформления.
class TestSkin : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    /// @brief Яркость цвета, 0…255.
    static double bright(const QColor &c) { return 0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue(); }
    /// @brief Контраст двух цветов по WCAG.
    static double contrast(const QColor &a, const QColor &b)
    {
        const auto l = [](const QColor &c) {
            const auto f = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * f(c.redF()) + 0.7152 * f(c.greenF()) + 0.0722 * f(c.blueF());
        };
        const double x = l(a), y = l(b);
        return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
    }

private slots:
    void initTestCase()
    {
        qputenv("APPDATA", QFile::encodeName(m_dir.path()));
        theme::setProgram(QStringLiteral("tmcgrout"));
        theme::apply();
    }
    void cleanup() { tmcskin::setSetting(tmcskin::Mode::Dark); }

    /// Каждый цвет оформления, записанный в исходниках, имеет светлую пару.
    void everyColourHasPair()
    {
        tmcskin::setSetting(tmcskin::Mode::Light);
        static const QRegularExpression text(QStringLiteral("#([0-9a-fA-F]{6})\\b")), code(QStringLiteral("tmcskin::color\\((?:QColor\\()?0x(\\w\\w)(?:, 0x)?(\\w\\w)(?:, 0x)?(\\w\\w)"));
        // Белый и чёрный на бумаге, образцы красок и светлые правила самого модуля — не цвета оформления.
        const QStringList foreign = {QStringLiteral("skin/"), QStringLiteral("colorscale"), QStringLiteral("core/palette")};
        const QStringList plain = {QStringLiteral("ffffff"), QStringLiteral("000000"), QStringLiteral("111827"), QStringLiteral("087464")};
        QStringList missing;
        int seen = 0;
        QDirIterator it(QStringLiteral(TMC_SRC), {QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            if (std::any_of(foreign.begin(), foreign.end(), [&](const QString &f) { return path.contains(f); }))
                continue;
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString body = QString::fromUtf8(f.readAll());
            for (const QRegularExpression *re : {&text, &code})
                for (auto m = re->globalMatch(body); m.hasNext();) {
                    const auto one = m.next();
                    const QString hex = (re == &text ? one.captured(1) : one.captured(1) + one.captured(2) + one.captured(3)).toLower();
                    ++seen;
                    if (!plain.contains(hex) && tmcskin::color(QRgb(hex.toUInt(nullptr, 16))).name().mid(1) == hex)
                        missing << hex + QLatin1Char(' ') + QFileInfo(path).fileName();
                }
        }
        QVERIFY(seen > 300);
        QVERIFY2(missing.isEmpty(), qPrintable(missing.join(QStringLiteral("; "))));
    }

    /// Стили возвращаются к тёмным без потерь, а повторный перевод ничего не меняет.
    void sheetReturnsExactly()
    {
        tmcskin::setSetting(tmcskin::Mode::Dark);
        const QString dark = theme::styleSheet();
        QVERIFY(dark.contains(QLatin1String("#0a0e16")));
        QLabel l(QStringLiteral("<span style='color:#ff6b6b'>x</span>"));
        const QString own = QStringLiteral("QLabel { background: #0a0e16; color: #e7eef7; border: 1px solid rgba(52, 227, 196, 0.45); }"
                                           "QPushButton:checked { background: #34e3c4; color: #0a0e16; }");
        l.setStyleSheet(own);
        l.show();
        tmcskin::setSetting(tmcskin::Mode::Light);
        const QString light = l.styleSheet();
        QVERIFY(!light.contains(QLatin1String("#0a0e16")) && !light.contains(QLatin1String("227")));
        QVERIFY(light.contains(QLatin1String("background: #f4f6fa; color: #0f1724")));
        QVERIFY(light.contains(QLatin1String("background: #087464; color: #fffffd")));
        QVERIFY(l.text().contains(QLatin1String("#c62828")));
        QCOMPARE(tmcskin::css(light), light);
        QVERIFY(theme::styleSheet() != dark);
        tmcskin::setSetting(tmcskin::Mode::Dark);
        QCOMPARE(l.styleSheet(), own);
        QVERIFY(l.text().contains(QLatin1String("#ff6b6b")));
        QCOMPARE(theme::styleSheet(), dark);
    }

    /// Стили, поставленные при светлом оформлении, сразу светлые.
    void sheetSetLater()
    {
        tmcskin::setSetting(tmcskin::Mode::Light);
        QWidget w;
        w.show();
        w.setStyleSheet(QStringLiteral("color:#e3b341;"));
        QCOMPARE(w.styleSheet(), QStringLiteral("color:#8a5a00;"));
    }

    /// Текст читается: контраст с подложками не ниже 4,5.
    void textIsReadable()
    {
        tmcskin::setSetting(tmcskin::Mode::Light);
        for (const QColor &back : {theme::bg(), theme::surface()})
            for (const QColor &ink : {theme::text(), theme::textDim(), theme::textMute(), theme::accent(), theme::danger(), theme::ok(), theme::warn()})
                QVERIFY2(contrast(back, ink) >= 4.5, qPrintable(ink.name() + QLatin1Char(' ') + QString::number(contrast(back, ink))));
        QVERIFY(contrast(theme::accent(), Qt::white) >= 4.5);
    }

    /// Выбор записан, меню его показывает, окна узнают о смене.
    void choiceIsRemembered()
    {
        QMenu menu;
        QMenu *themes = tmcskin::addThemeMenu(&menu);
        QCOMPARE(themes->actions().size(), 3);
        QSignalSpy spy(tmcskin::notifier(), &tmcskin::Notifier::changed);
        themes->actions().at(1)->trigger();
        QTRY_VERIFY(tmcskin::light());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(int(tmcskin::setting()), int(tmcskin::Mode::Light));
        QMenu again;
        QVERIFY(tmcskin::addThemeMenu(&again)->actions().at(1)->isChecked());
        themes->actions().at(1)->trigger();
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
    }

    /// Запомненные цвета живут в обоих оформлениях; белая кривая остаётся белой.
    void storedColours()
    {
        const QColor accent(0x34, 0xe3, 0xc4), own(1, 2, 3), white(Qt::white);
        tmcskin::setSetting(tmcskin::Mode::Light);
        const QColor shown = tmcskin::color(accent);
        QVERIFY(shown != accent);
        QCOMPARE(tmcskin::origin(shown), accent);
        QCOMPARE(tmcskin::current(shown), shown);
        QCOMPARE(tmcskin::current(own), own);
        tmcskin::setSetting(tmcskin::Mode::Dark);
        QCOMPARE(tmcskin::current(shown), accent);
        QCOMPARE(tmcskin::current(white), white);
        QCOMPARE(tmcskin::origin(shown), shown);
    }

    /// Числа R, G, B в окне выбора цвета видны: место под три цифры есть.
    void pickerNumbersFit()
    {
        TmcColorPickerDialog d(QColor(255, 128, 200), nullptr, QString());
        d.show();
        QCoreApplication::processEvents();
        const QList<QSpinBox *> spins = d.findChildren<QSpinBox *>();
        QVERIFY(spins.size() >= 3);
        for (QSpinBox *s : spins) {
            const QLineEdit *e = s->findChild<QLineEdit *>();
            const QString seen = QStringLiteral("%1: %2x%3 at %4,%5 in %6x%7").arg(s->text()).arg(e->width()).arg(e->height()).arg(e->x()).arg(e->y()).arg(s->width()).arg(s->height());
            QVERIFY2(e->contentsRect().width() >= e->fontMetrics().horizontalAdvance(QStringLiteral("255")) + 4 && e->height() >= e->fontMetrics().height(), qPrintable(seen));
        }
    }

    /// Плитка значка светлеет, рисунок на ней темнеет; тёмный значок не меняется.
    void iconsFollow()
    {
        const QIcon icon = theme::commandIcon(QStringLiteral("ID_FILE_OPEN"));
        QVERIFY(!icon.isNull());
        const QImage dark = icon.pixmap(64, 64).toImage();
        tmcskin::setSetting(tmcskin::Mode::Light);
        const QImage light = icon.pixmap(64, 64).toImage();
        const QPoint tile(32, 6);
        QVERIFY(bright(dark.pixelColor(tile)) < 80);
        QVERIFY(bright(light.pixelColor(tile)) > 200);
        tmcskin::setSetting(tmcskin::Mode::Dark);
        QCOMPARE(icon.pixmap(64, 64).toImage(), dark);
        // Нарисованный программой значок тоже меняется, даже уже поставленный на кнопку.
        const QIcon drawn = fullScreenIcon();
        const QPoint line(8, 12);
        QVERIFY(bright(drawn.pixmap(44, 44).toImage().pixelColor(line)) > 200);
        tmcskin::setSetting(tmcskin::Mode::Light);
        QVERIFY(bright(drawn.pixmap(44, 44).toImage().pixelColor(line)) < 60);
    }
};

QTEST_MAIN(TestSkin)
#include "tst_skin.moc"
