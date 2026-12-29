/// @file tmcskin.cpp
/// @brief Реализация `tmcskin.h`.
#include "tmcskin.h"

#include "i18n/tmci18n.h"

#include <QActionGroup>
#include <QApplication>
#include <QCache>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QHash>
#include <QIconEngine>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleHints>
#include <QStyleOption>
#include <QSvgRenderer>
#include <QWidget>
#include <QWindow>

#include <algorithm>
#include <cmath>

#ifdef _WIN32
#include <windows.h>
#endif

namespace tmcskin {

namespace {

/// Пара цветов: тёмная и светлая тема.
struct Pair { QRgb dark, light; };

/// Светлые значения не повторяются: по ним открытое окно перекрашивается обратно.
/// Образец — светлое оформление TMC SAPR; рамки и слабый текст темнее, чем там, чтобы их было видно.
const Pair kPairs[] = {
    // Подложки
    {0x0a0e16, 0xf4f6fa}, {0x070a10, 0xe4e9f1}, {0x0e1320, 0xf8fafc}, {0x131a28, 0xffffff}, {0x1a2335, 0xeef2f7},
    {0x1b2436, 0xe9eef5}, {0x10151f, 0xeceff4}, {0x0f1520, 0xdfe5ee}, {0x173a37, 0xd5efe9}, {0x1e3f39, 0xcfe6e1},
    {0x1a2233, 0xdde3ec}, {0x151c2b, 0xe1e6ee}, {0x0d111a, 0xf1f4f9}, {0x283448, 0xb8c3d3},
    // Рамки, сетка
    {0x243049, 0xb9c4d4}, {0x1d2740, 0xcdd6e2}, {0x3a4a6b, 0x7d8ca3}, {0x3a4a66, 0xb3bfce}, {0x34506b, 0x8fa0b8},
    // Текст
    {0xe7eef7, 0x0f1724}, {0xd7e2f0, 0x1a2536}, {0x9fb0c8, 0x3b4a60}, {0x6c7d97, 0x5b6b82}, {0x4a5568, 0x8491a5}, {0x4d6b66, 0x5f7f79},
    // Акцент и состояния
    {0x34e3c4, 0x087464}, {0x5cebd1, 0x0a8573}, {0x2bc9ad, 0x065e51}, {0x06231e, 0xfffffe}, {0xb07cff, 0x7a3fd0}, {0xffcf5c, 0x946200},
    {0xe3b341, 0x8a5a00}, {0xffd166, 0x8b5b01}, {0xff6b6b, 0xc62828}, {0xf47067, 0xc52a26}, {0x5ce08a, 0x1b7a3a}, {0xffd84d, 0x966400},
    // Кривые графиков
    {0x7fd8ff, 0x0b7fab}, {0x4f7dff, 0x2448c8}, {0xff7a45, 0xc24e12}, {0x6a8cff, 0x3a56d4}, {0xffb454, 0xb85c00}, {0x7aa2ff, 0x2f5bd3},
    {0xff7ba5, 0xc2185b}, {0xb7e05a, 0x587a00}, {0xc792ea, 0x9b2fb8}, {0x6ca8ff, 0x2b62c9}, {0xff7a59, 0xc04a1e}, {0x9be35c, 0x4a7f00},
    {0xb39dff, 0x6a4fd0}, {0xe06cc8, 0xa62b8a}, {0x7fb8ff, 0x1f66b5}, {0xff9d5c, 0xb8560e}, {0xc98bff, 0x8a3fc6}, {0x6aa8ff, 0x2a63c4},
    {0xff5fd2, 0xb0248c}, {0xc9a03e, 0x86660f}, {0x1a9a83, 0x0f7a68}, {0x3fae68, 0x24803f}, {0x7a55d6, 0x6040bf}, {0xc24848, 0xa83232},
    // Чертёж и трёхмерный вид TPL Designer
    {0x5ca8ff, 0x1e62c0}, {0xc05cff, 0x8b2fd0}, {0x8f7aff, 0x5b45c9}, {0xff5cd0, 0xae238a}, {0xff9f43, 0xb35a08}, {0xd28bff, 0x8c40c8},
    {0xc9a27e, 0x8a5f38}, {0xb48cff, 0x7347c9}, {0x6a6f78, 0x6b717b}, {0x5fb4ff, 0x1c68bd}, {0xa0a8b8, 0x565f70}, {0xffe066, 0x8f6b04},
    // Круговая диаграмма
    {0x2f6257, 0xa9d3ca}, {0x6fb8a4, 0x2f7f6d},
};

/// Белый текст на заливке акцентом: в тёмной теме он цвета подложки, `#0a0e16`.
constexpr QRgb kInk = 0xfffffd;

bool g_light = false;
std::function<void()> g_apply;

/// Таблица в обе стороны.
struct Table
{
    QHash<QRgb, QRgb> toLight, toDark;
    Table()
    {
        for (const Pair &p : kPairs) {
            toLight.insert(p.dark, p.light);
            toDark.insert(p.light, p.dark);
        }
        toDark.insert(kInk, 0x0a0e16);
    }
};
const Table &table()
{
    static const Table t;
    return t;
}

QString hex(QRgb c) { return QStringLiteral("#%1").arg(c & 0xffffff, 6, 16, QLatin1Char('0')); }

/// @brief Заменяет цвета текста по таблице.
/// @param[in] text     таблица стилей или размеченный текст
/// @param[in] toLight  направление
QString swapped(const QString &text, bool toLight)
{
    static const QRegularExpression re(QStringLiteral("((?:^|[\\s;{\"'])(?:selection-)?color\\s*:\\s*)?#([0-9a-fA-F]{6})\\b"));
    static const QRegularExpression arrow(QStringLiteral("(/(?:arrow_up|arrow_down|check))(_light)?\\.svg"));
    const auto &map = toLight ? table().toLight : table().toDark;
    QString out;
    qsizetype last = 0;
    for (auto it = re.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        const QRgb c = m.captured(2).toUInt(nullptr, 16);
        const auto found = map.constFind(c);
        if (found == map.constEnd())
            continue;
        const bool ink = toLight && c == 0x0a0e16 && m.capturedLength(1) > 0;
        out += text.mid(last, m.capturedStart(2) - 1 - last) + hex(ink ? kInk : *found);
        last = m.capturedEnd();
    }
    out += text.mid(last);
    // Полупрозрачные заливки
    static const QRegularExpression rgba(QStringLiteral("rgba\\(\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)"));
    if (out.contains(QLatin1String("rgba("))) {
        const QString from = out;
        out.clear();
        last = 0;
        for (auto it = rgba.globalMatch(from); it.hasNext();) {
            const auto m = it.next();
            const QRgb c = qRgb(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt()) & 0xffffff;
            const QColor now(QRgb(map.value(c, c)));
            out += from.mid(last, m.capturedStart() - last) + QStringLiteral("rgba(%1, %2, %3").arg(now.red()).arg(now.green()).arg(now.blue());
            last = m.capturedEnd();
        }
        out += from.mid(last);
    }
    if (out.contains(QLatin1String(".svg")))
        out.replace(arrow, toLight ? QStringLiteral("\\1_light.svg") : QStringLiteral("\\1.svg"));
    return out;
}

QString settingsPath()
{
    QString base = qEnvironmentVariable("APPDATA");
    if (base.isEmpty())
        base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return QDir(base).filePath(QStringLiteral("TMC_Suite_Qt/Common.ini"));
}

/// @brief Действует ли при этом выборе светлая тема.
bool effective(Mode m)
{
    if (m != Mode::System)
        return m == Mode::Light;
    // Как в Windows; система не сообщает — прежнее тёмное оформление.
    return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Light;
}

/// @brief Красит заголовок и рамку окна (Windows 11; прежние версии просьбу не замечают).
void paintFrame(QWidget *w)
{
#ifdef _WIN32
    if (!w->isWindow() || !w->internalWinId() || w->windowType() == Qt::ToolTip || w->windowType() == Qt::Popup
        || QGuiApplication::platformName() != QLatin1String("windows"))
        return;
    using Set = HRESULT(WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
    static const Set set = [] {
        HMODULE lib = LoadLibraryW(L"dwmapi.dll");
        return lib ? reinterpret_cast<Set>(reinterpret_cast<void *>(GetProcAddress(lib, "DwmSetWindowAttribute"))) : nullptr;
    }();
    if (!set)
        return;
    constexpr DWORD kBorder = 34, kCaption = 35, kText = 36;
    constexpr COLORREF kDefault = 0xffffffff;
    const HWND h = reinterpret_cast<HWND>(w->internalWinId());
    const COLORREF caption = g_light ? RGB(0xe4, 0xe9, 0xf1) : kDefault, text = g_light ? RGB(0x0f, 0x17, 0x24) : kDefault,
                   border = g_light ? RGB(0x8f, 0xa0, 0xb8) : kDefault;
    set(h, kCaption, &caption, sizeof caption);
    set(h, kText, &text, sizeof text);
    set(h, kBorder, &border, sizeof border);
#else
    Q_UNUSED(w);
#endif
}

/// @brief Перекрашивает собственные стили и размеченный текст виджета.
/// @param[in,out] w        виджет
/// @param[in]     toLight  направление
void repaint(QWidget *w, bool toLight)
{
    const QString own = w->styleSheet();
    if (!own.isEmpty()) {
        const QString now = swapped(own, toLight);
        if (now != own)
            w->setStyleSheet(now);
    }
    if (auto *l = qobject_cast<QLabel *>(w)) {
        const QString s = l->text();
        if (s.contains(QLatin1Char('#')) && s.contains(QLatin1Char('<'))) {
            const QString now = swapped(s, toLight);
            if (now != s)
                l->setText(now);
        }
    }
}

/// @brief Стили, записанные в коде тёмными цветами, переводит в светлые в тот миг, когда их ставят виджету.
class Filter : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (!o->isWidgetType())
            return false;
        auto *w = static_cast<QWidget *>(o);
        if (g_light && (e->type() == QEvent::StyleChange || e->type() == QEvent::Polish))
            repaint(w, true);
        if (e->type() == QEvent::Show && w->isWindow())
            paintFrame(w);
        return false;
    }
};

/// @brief Меняет тему открытых окон.
void change(bool light)
{
    g_light = light;
    if (g_apply)
        g_apply();
    const QWidgetList all = QApplication::allWidgets();
    for (QWidget *w : all) {
        repaint(w, light);
        if (w->isWindow() && w->isVisible())
            paintFrame(w);
    }
    emit notifier()->changed();
    for (QWidget *w : QApplication::allWidgets())
        w->update();
}

/// @brief Светлая пара цвета значка: подложка плитки светлая, серый рисунок тёмный, яркие цвета гуще.
QRgb iconColor(QRgb c)
{
    static const QHash<QRgb, QRgb> own = {
        // Плитка
        {0x27334b, 0xffffff}, {0x151d2d, 0xe3e9f1}, {0x2c3a57, 0xaebacb},
        // Лампочки «включено» и «выключено» читаются на любой плитке
        {0xa5f3c0, 0x7fdca3}, {0x1f9a55, 0x168046}, {0xffb0a8, 0xf79a90}, {0xd23b3b, 0xc22a2a}, {0x1e5c37, 0x1e5c37}, {0x6e1b1b, 0x6e1b1b},
        {0xffffff, 0xffffff}, {0x000000, 0x5b6b82}, {0x0a0e16, 0x26344a},
    };
    const auto it = own.constFind(c);
    if (it != own.constEnd())
        return *it;
    float h, s, l;
    QColor(c).getHslF(&h, &s, &l);
    if (s < 0.35f)
        l = l > 0.5f ? 0.62f - 0.42f * (l - 0.5f) * 2 : l;      // светло-серый рисунок — в тёмно-серый
    else if (l > 0.42f)
        l = 0.42f + 0.25f * (l - 0.42f);                         // блики остаются светлее основного цвета
    return QColor::fromHslF(std::max(0.f, h), s, std::clamp(l, 0.f, 1.f)).rgb();
}

/// @brief Значок из `.svg`: рисуется заново в цветах темы.
class Engine : public QIconEngine
{
public:
    Engine(const QString &off, const QString &on) : m_off(off), m_on(on) {}
    QIconEngine *clone() const override { return new Engine(m_off, m_on); }
    QString key() const override { return QStringLiteral("tmcskin"); }
    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override { return size; }
    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        const qreal dpr = p->device() ? p->device()->devicePixelRatio() : 1;
        p->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, dpr));
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1); }
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        const QSize px = size * scale;
        const quint64 key = quint64(px.width()) << 32 | quint64(px.height()) << 8 | quint64(mode) << 4 | quint64(state) << 1 | quint64(g_light);
        if (const QPixmap *ready = m_cache.object(key))
            return *ready;
        QSvgRenderer r(svg(state == QIcon::On && !m_on.isEmpty() ? m_on : m_off));
        QPixmap pm(px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        const QSizeF s = QSizeF(r.defaultSize()).scaled(px, Qt::KeepAspectRatio);
        r.render(&p, QRectF(QPointF((px.width() - s.width()) / 2, (px.height() - s.height()) / 2), s));
        p.end();
        // Переключатель и недоступный показывает своё состояние.
        if (mode == QIcon::Disabled && m_on.isEmpty()) {
            QStyleOption opt;
            opt.palette = QGuiApplication::palette();
            pm = QApplication::style()->generatedIconPixmap(mode, pm, &opt);
        }
        pm.setDevicePixelRatio(scale);
        m_cache.insert(key, new QPixmap(pm));
        return pm;
    }

private:
    QString m_off, m_on;
    QCache<quint64, QPixmap> m_cache{24};
};

/// @brief Значок, нарисованный программой.
class DrawnEngine : public QIconEngine
{
public:
    using Draw = std::function<void(QPainter &, int, bool)>;
    explicit DrawnEngine(Draw draw) : m_draw(std::move(draw)) {}
    QIconEngine *clone() const override { return new DrawnEngine(m_draw); }
    QString key() const override { return QStringLiteral("tmcskin-drawn"); }
    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override { return size; }
    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        p->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, p->device() ? p->device()->devicePixelRatio() : 1));
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1); }
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State, qreal scale) override
    {
        const QSize px = size * scale;
        const int side = std::min(px.width(), px.height());
        QPixmap pm(px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate((px.width() - side) / 2, (px.height() - side) / 2);
        m_draw(p, side, mode == QIcon::Disabled);
        p.end();
        pm.setDevicePixelRatio(scale);
        return pm;
    }

private:
    Draw m_draw;
};

} // namespace

Mode setting()
{
    const QString v = QSettings(settingsPath(), QSettings::IniFormat).value(QStringLiteral("UI/Theme")).toString();
    return v.compare(QLatin1String("light"), Qt::CaseInsensitive) == 0 ? Mode::Light
         : v.compare(QLatin1String("dark"), Qt::CaseInsensitive) == 0 ? Mode::Dark : Mode::System;
}

/// @brief Просит Qt и Windows о том же оформлении: от этого зависят заголовок окна и стандартные окна.
static void tellSystem(Mode m)
{
    QGuiApplication::styleHints()->setColorScheme(m == Mode::System ? Qt::ColorScheme::Unknown
                                                  : m == Mode::Light ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark);
}

void setSetting(Mode mode)
{
    QSettings(settingsPath(), QSettings::IniFormat)
        .setValue(QStringLiteral("UI/Theme"), mode == Mode::Light ? QStringLiteral("light") : mode == Mode::Dark ? QStringLiteral("dark") : QStringLiteral("system"));
    tellSystem(mode);
    if (effective(mode) != g_light)
        change(!g_light);
}

bool light() { return g_light; }

QColor color(QRgb dark)
{
    const QRgb c = dark & 0xffffff;
    return QColor(QRgb(g_light ? table().toLight.value(c, c) : c));
}

QColor color(const QColor &dark)
{
    QColor c = color(dark.rgb());
    c.setAlpha(dark.alpha());
    return c;
}

QColor origin(const QColor &shown)
{
    const QRgb c = shown.rgb() & 0xffffff;
    QColor out(QRgb(table().toDark.value(c, c)));
    out.setAlpha(shown.alpha());
    return g_light ? out : shown;
}

QColor current(const QColor &any)
{
    if (g_light)
        return color(any);
    const QRgb c = any.rgb() & 0xffffff;
    if (c == 0xffffff)
        return any;
    QColor out(QRgb(table().toDark.value(c, c)));
    out.setAlpha(any.alpha());
    return out;
}

QString css(const QString &dark) { return g_light ? swapped(dark, true) : dark; }

QString inputRules()
{
    if (!g_light)
        return QString();
    // Поле ввода: чёрная рамка, белое внутри, тёмный текст. Списки и таблицы — с обычной рамкой.
    return QStringLiteral(R"(
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit, QDateTimeEdit {
    background: #ffffff; color: #0f1724; border-color: #111827;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus, QTextEdit:focus { border-color: #087464; }
QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled, QPlainTextEdit:disabled {
    background: #eceff4; color: #5b6b82; border-color: #8fa0b8;
}
QLineEdit[readOnly="true"], QPlainTextEdit[readOnly="true"], QTextEdit[readOnly="true"] { background: #f8fafc; border-color: #8fa0b8; }
QGroupBox QLineEdit, QGroupBox QSpinBox, QGroupBox QDoubleSpinBox, QGroupBox QComboBox { background: #ffffff; }
QGroupBox QLineEdit:disabled, QGroupBox QSpinBox:disabled, QGroupBox QDoubleSpinBox:disabled, QGroupBox QComboBox:disabled { background: #eceff4; }
QListWidget, QTreeWidget, QTableWidget { background: #ffffff; color: #0f1724; border-color: #8fa0b8; gridline-color: #dde3ec; }
QListWidget::item:hover, QTreeWidget::item:hover { background: #eef2f7; }
QCheckBox::indicator:unchecked, QRadioButton::indicator:unchecked { background: #ffffff; border-color: #3b4a60; }
QMenu, QComboBox QAbstractItemView { border: 1px solid #7d8ca3; }
)");
}

QByteArray svg(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QByteArray data = f.readAll();
    if (!g_light)
        return data;
    static const QRegularExpression re(QStringLiteral("#([0-9a-fA-F]{6})\\b"));
    const QString text = QString::fromUtf8(data);
    QString out;
    qsizetype last = 0;
    for (auto it = re.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        out += text.mid(last, m.capturedStart() - last) + hex(iconColor(m.captured(1).toUInt(nullptr, 16)));
        last = m.capturedEnd();
    }
    return (out + text.mid(last)).toUtf8();
}

QIcon icon(const QString &off, const QString &on) { return QIcon(new Engine(off, on)); }

QIcon drawnIcon(std::function<void(QPainter &, int, bool)> draw) { return QIcon(new DrawnEngine(std::move(draw))); }

void install(std::function<void()> apply)
{
    const Mode m = setting();
    tellSystem(m);
    g_light = effective(m);
    g_apply = std::move(apply);
    g_apply();
    static bool once = false;
    if (once)
        return;
    once = true;
    qApp->installEventFilter(new Filter(qApp));
    QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, qApp, [] {
        const bool now = effective(setting());
        if (now != g_light)
            change(now);
    });
}

QMenu *addThemeMenu(QMenu *parent)
{
    QMenu *m = parent->addMenu(QString());
    m->setObjectName(QStringLiteral("themeMenu"));
    auto *group = new QActionGroup(m);
    const Mode cur = setting();
    const auto add = [&](Mode mode, const char *name) {
        QAction *a = m->addAction(QString());
        a->setObjectName(QLatin1String(name));
        a->setCheckable(true);
        a->setChecked(mode == cur);
        group->addAction(a);
        // Меню закрывается раньше, чем перекрашиваются окна.
        QObject::connect(a, &QAction::triggered, m, [mode] { setSetting(mode); }, Qt::QueuedConnection);
    };
    add(Mode::System, "themeSystem");
    add(Mode::Light, "themeLight");
    add(Mode::Dark, "themeDark");
    retranslate(m);
    return m;
}

void retranslate(QMenu *m)
{
    m->setTitle(tmci18n::tr("Оформление", "Theme"));
    const QList<QAction *> a = m->actions();
    a.value(0)->setText(tmci18n::tr("Как в Windows", "Same as Windows"));
    a.value(1)->setText(tmci18n::tr("Светлое", "Light"));
    a.value(2)->setText(tmci18n::tr("Тёмное", "Dark"));
}

Notifier *notifier()
{
    static QPointer<Notifier> n;
    if (!n) {
        n = new Notifier;
        n->setParent(qApp);
    }
    return n;
}

} // namespace tmcskin
