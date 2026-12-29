/// @file filedrop.cpp
/// @brief Реализация приёма файлов перетаскиванием: фильтр событий приложения и накладка с анимацией.
#include "filedrop.h"

#include "i18n/tmci18n.h"
#include "theme.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QWidget>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kAppearMs = 160.0;  // появление накладки
constexpr int kDropMs = 420;         // листок «входит» в окно

double ease(double t) { t = std::clamp(t, 0.0, 1.0); return 1.0 - std::pow(1.0 - t, 3.0); }

/// @brief Накладка поверх окна: пунктирная рамка, листок с именем файла и подпись.
class Overlay : public QWidget
{
public:
    explicit Overlay(QWidget *window) : QWidget(window)
    {
        setObjectName(QStringLiteral("fileDropOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setStyleSheet(QStringLiteral("background: transparent;"));
        m_timer.setInterval(16);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            if (m_dropped && m_dropClock.elapsed() >= kDropMs)
                finish();
            else
                update();
        });
        hide();
    }

    void showFiles(const QStringList &files, bool good, const QString &hint)
    {
        m_files = files;
        m_good = good;
        m_hint = hint;
        m_dropped = false;
        m_done = nullptr;
        setGeometry(parentWidget()->rect());
        if (!isVisible()) {
            m_clock.start();
            show();
        }
        raise();
        m_timer.start();
        update();
    }
    void drop(std::function<void()> done)
    {
        m_done = std::move(done);
        m_dropped = true;
        m_hint = tmci18n::tr("Открываю…", "Opening…");
        m_dropClock.start();
    }
    void leave()
    {
        if (!m_dropped)
            finish();
    }
    void follow() { if (isVisible()) setGeometry(parentWidget()->rect()); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const double in = ease(m_clock.elapsed() / kAppearMs);
        const double out = m_dropped ? std::clamp(m_dropClock.elapsed() / double(kDropMs), 0.0, 1.0) : 0.0;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        QColor veil = theme::bg();
        veil.setAlphaF(float(0.80 * in * (1.0 - 0.6 * out)));
        p.fillRect(rect(), veil);

        const QColor tone = m_good ? theme::accent() : theme::danger();
        // Рамка: пунктир бежит по кругу, пока файл над окном.
        const QRectF frame = QRectF(rect()).adjusted(14, 14, -14, -14);
        QPen pen(tone, 2.4);
        pen.setDashPattern({5.0, 4.0});
        pen.setDashOffset(-(m_clock.elapsed() / 45.0));
        p.setOpacity(in * (1.0 - out));
        p.setPen(m_good ? pen : QPen(tone, 2.4));
        QColor tint = tone;
        tint.setAlpha(18);
        p.setBrush(tint);
        p.drawRoundedRect(frame, 16, 16);

        // Круг расходится от места, куда листок вошёл.
        const QPointF c(width() / 2.0, height() / 2.0 - 14);
        if (m_dropped) {
            QColor ring = tone;
            ring.setAlphaF(float(0.55 * (1.0 - out)));
            p.setOpacity(1.0);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(ring, 3));
            const double rad = 30 + ease(out) * std::hypot(width(), height()) * 0.5;
            p.drawEllipse(c, rad, rad);
        }

        // Листок файла: плавно покачивается, при отпускании уменьшается и уходит внутрь.
        const bool low = height() < 220;    // сжатое окно ядра: только листок и строка
        const double h = low ? std::max(26.0, height() * 0.34) : 96.0;
        const double bob = m_dropped ? 0.0 : std::sin(m_clock.elapsed() / 260.0) * (low ? 2.0 : 5.0);
        const double scale = (0.7 + 0.3 * in) * (1.0 - 0.75 * ease(out)) * h / 96.0;
        p.setOpacity(in * (1.0 - out * out));
        p.save();
        p.translate(low ? QPointF(width() / 2.0 - std::min(180.0, width() * 0.3), height() / 2.0 + bob) : c + QPointF(0, bob - 34));
        p.scale(scale, scale);
        drawSheet(p, tone);
        p.restore();

        p.setOpacity(in * (1.0 - 0.3 * out));
        QFont big = font();
        big.setPointSizeF(low ? 10 : 14);
        big.setBold(true);
        QFont plain = font();
        plain.setPointSizeF(low ? 8.5 : 10.5);
        const QString name = m_files.size() > 1
            ? tmci18n::tr("Файлов: %1", "Files: %1").arg(m_files.size())
            : QFileInfo(m_files.value(0)).fileName();
        const double x0 = low ? width() / 2.0 - std::min(180.0, width() * 0.3) + 34 : 30;
        const double w = width() - x0 - 30;
        const double y0 = low ? height() / 2.0 - 20 : c.y() + 34;
        const int al = low ? int(Qt::AlignLeft | Qt::AlignVCenter) : int(Qt::AlignHCenter | Qt::AlignVCenter);
        p.setPen(theme::text());
        p.setFont(big);
        p.drawText(QRectF(x0, y0, w, low ? 20 : 30), al, QFontMetrics(big).elidedText(name, Qt::ElideMiddle, int(w)));
        p.setPen(m_good ? theme::textDim() : tone);
        p.setFont(plain);
        p.drawText(QRectF(x0, y0 + (low ? 20 : 32), w, low ? 18 : 24), al, QFontMetrics(plain).elidedText(m_hint, Qt::ElideRight, int(w)));
    }

private:
    void drawSheet(QPainter &p, const QColor &tone)
    {
        QPainterPath s;
        s.moveTo(-34, -46);
        s.lineTo(14, -46);
        s.lineTo(34, -26);
        s.lineTo(34, 46);
        s.lineTo(-34, 46);
        s.closeSubpath();
        p.setPen(QPen(tone, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(theme::surface());
        p.drawPath(s);
        p.drawPolyline(QPolygonF({{14, -46}, {14, -26}, {34, -26}}));
        QFont f = font();
        f.setPixelSize(17);
        f.setBold(true);
        p.setFont(f);
        p.setPen(tone);
        p.drawText(QRectF(-32, -20, 64, 26), Qt::AlignCenter,
                   m_files.size() > 1 ? QStringLiteral("×%1").arg(m_files.size())
                                      : QFileInfo(m_files.value(0)).suffix().left(5).toUpper());
        // Стрелка внутрь (или крест — такой файл программа не открывает).
        p.setPen(QPen(tone, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (m_good) {
            const double k = m_dropped ? 0.0 : std::fmod(m_clock.elapsed() / 700.0, 1.0) * 5.0;
            p.drawLine(QPointF(0, 10 + k), QPointF(0, 30 + k));
            p.drawPolyline(QPolygonF({{-8, 22 + k}, {0, 30 + k}, {8, 22 + k}}));
        } else {
            p.drawLine(QPointF(-8, 14), QPointF(8, 30));
            p.drawLine(QPointF(8, 14), QPointF(-8, 30));
        }
    }
    void finish()
    {
        m_timer.stop();
        hide();
        m_dropped = false;
        if (auto done = std::exchange(m_done, nullptr))
            QTimer::singleShot(0, parentWidget(), done);
    }

    QTimer m_timer;
    QElapsedTimer m_clock, m_dropClock;
    QStringList m_files;
    QString m_hint;
    bool m_good = true, m_dropped = false;
    std::function<void()> m_done;
};

/// @brief Ловит перетаскивание над любой частью окна: поля ввода иначе приняли бы путь как текст.
class Filter : public QObject
{
public:
    Filter(QWidget *window, const filedrop::Options &o) : QObject(window), m_window(window), m_opt(o), m_overlay(new Overlay(window))
    {
        window->setAcceptDrops(true);
        qApp->installEventFilter(this);
    }

    bool eventFilter(QObject *o, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::DragEnter:
        case QEvent::DragMove:
        case QEvent::DragLeave:
        case QEvent::Drop:
            break;
        case QEvent::Resize:
            if (o == m_window)
                m_overlay->follow();
            return false;
        default:
            return false;
        }
        auto *w = qobject_cast<QWidget *>(o);
        if (!w || w->window() != m_window)
            return false;
        if (e->type() == QEvent::DragLeave) {
            if (!m_active)
                return false;
            m_active = false;
            // Переход между частями окна — тоже «ушёл»: накладка гаснет, только если файл не вернулся.
            QTimer::singleShot(40, this, [this] { if (!m_active) m_overlay->leave(); });
            return true;
        }
        auto *d = static_cast<QDropEvent *>(e);
        const QStringList all = localFiles(d->mimeData());
        if (all.isEmpty())
            return false;       // не файлы (текст, ссылка) — как раньше
        QStringList good;
        for (const QString &f : all)
            if (suits(f) && (m_opt.many || good.isEmpty()))
                good << f;
        const bool ok = !good.isEmpty() && !QApplication::activeModalWidget();
        if (e->type() == QEvent::Drop) {
            m_active = false;
            if (!ok) {
                m_overlay->leave();
                d->ignore();
                return true;
            }
            d->setDropAction(Qt::CopyAction);
            d->accept();
            auto open = m_opt.open;
            QPointer<QWidget> win(m_window);
            m_overlay->drop([open, good, win] {
                if (!win)
                    return;
                win->raise();
                win->activateWindow();
                open(good);
            });
            return true;
        }
        m_active = true;
        if (e->type() == QEvent::DragEnter || !m_overlay->isVisible()) {
            m_overlay->showFiles(ok ? good : all, ok,
                                 !ok ? tmci18n::tr("Такой файл эта программа не открывает", "This program does not open such files")
                                 : m_opt.hint ? m_opt.hint(good)
                                              : tmci18n::tr("Отпустите — файл откроется", "Drop to open the file"));
        }
        d->setDropAction(ok ? Qt::CopyAction : Qt::IgnoreAction);
        d->accept();            // принять и негодный: иначе «ушёл» не придёт и накладка останется
        return true;
    }

private:
    static QStringList localFiles(const QMimeData *m)
    {
        QStringList out;
        if (m && m->hasUrls())
            for (const QUrl &u : m->urls())
                if (u.isLocalFile() && QFileInfo(u.toLocalFile()).isFile())
                    out << u.toLocalFile();
        return out;
    }
    bool suits(const QString &f) const
    {
        const QString s = QFileInfo(f).suffix().toLower();
        if (m_opt.suffixes.isEmpty() && !m_opt.accepts)
            return true;
        return m_opt.suffixes.contains(s) || (m_opt.accepts && m_opt.accepts(f));
    }

    QWidget *m_window;
    filedrop::Options m_opt;
    Overlay *m_overlay;
    bool m_active = false;
};

} // namespace

void filedrop::install(QWidget *window, const Options &options)
{
    new Filter(window, options);
}
