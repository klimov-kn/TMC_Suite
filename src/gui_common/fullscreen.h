// fullscreen.h — полный экран: выбранная часть окна на весь экран, полоска с кнопкой выхода, гаснущие сообщения.

/// @file fullscreen.h
/// @brief Полный экран, одинаковый во всех программах пакета: F11 — включить и выключить, Esc — выйти.
///
/// Часть модуля «Общие средства интерфейса», библиотека `tmc_ui_base`. Остальные части окна скрываются, а при выходе
/// возвращаются вместе с местом, размером и панелями окна. Только поток интерфейса.
#pragma once

#include <QFrame>
#include <QIcon>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

QT_BEGIN_NAMESPACE
class QAction;
class QHBoxLayout;
class QLabel;
class QLayout;
class QMainWindow;
class QMdiArea;
class QMdiSubWindow;
class QMenu;
class QShortcut;
QT_END_NAMESPACE

/// @brief Полоска в правом верхнем углу: кнопки действий и выход. Видна, пока двигается мышь.
class FullScreenBar : public QFrame
{
    Q_OBJECT

public:
    /// @param window   окно, поверх которого стоит полоска
    /// @param actions  действия, доступные в полном экране; nullptr — разделитель
    FullScreenBar(QWidget *window, const QList<QAction *> &actions);
    /// @brief Показывает полоску и следит за мышью.
    void start();
    /// @brief Убирает полоску.
    void stop();

signals:
    /// Нажата кнопка выхода.
    void leave();

protected:
    /// @brief Держит полоску в углу при смене размера окна.
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void place();

    QTimer m_watch;
    QPoint m_mouse;
    int m_still = 0;
};

/// @brief Гаснущее сообщение поверх окна.
/// @param window  окно
/// @param text    текст; пусто — убрать прежнее сообщение
/// @param color   цвет рамки
/// @param msec    сколько показывать
void showToast(QWidget *window, const QString &text, const QColor &color, int msec);

/// @brief Значок «во весь экран».
QIcon fullScreenIcon();

/// @brief Добавляет главному окну программы просмотра полный экран графика: F11 и пункт меню.
/// @param window     главное окно
/// @param documents  область с окнами документов
/// @param menu       меню, в конец которого ставится пункт
/// @return Действие; недоступно, пока нет открытых документов.
QAction *addDocumentFullScreen(QMainWindow *window, QMdiArea *documents, QMenu *menu);

/// @brief Полный экран окна.
class FullScreen : public QObject
{
    Q_OBJECT

public:
    /// Возвращает часть окна, которая остаётся на экране; nullptr — сейчас показать нечего.
    using Content = std::function<QWidget *()>;

    /// @brief Добавляет окну полный экран; окном и владеет.
    /// @param window   окно верхнего уровня
    /// @param content  что остаётся на экране
    explicit FullScreen(QWidget *window, Content content);
    /// @brief Полный экран окна; nullptr — не добавлен.
    static FullScreen *of(const QWidget *window);

    /// Действия на полоске в углу.
    void setActions(const QList<QAction *> &actions) { m_actions = actions; }
    /// Полоска в углу не нужна: кнопка выхода есть в самом содержимом.
    void setBar(bool on) { m_withBar = on; }
    /// @brief Что сделать по Esc до выхода; true — клавиша потрачена, выходить не надо.
    void setEscape(std::function<bool()> first) { m_escape = std::move(first); }

    bool active() const { return m_active; }
    void setActive(bool on);
    void toggle() { setActive(!m_active); }
    /// @brief Включает полный экран для указанной части окна.
    void open(QWidget *content);

signals:
    /// Полный экран включён или выключен.
    void changed(bool on);

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void enter(QWidget *content);
    void leave();

    /// Скрытая часть окна.
    struct Hidden
    {
        QPointer<QWidget> widget;
        bool menu = false;      ///< строка меню: сжата, а не скрыта — в ней кнопки развёрнутого окна документа
    };
    struct Margins
    {
        QPointer<QLayout> layout;
        QMargins margins;
    };

    QWidget *m_window;
    Content m_content;
    std::function<bool()> m_escape;
    QList<QAction *> m_actions;
    QShortcut *m_out;
    FullScreenBar *m_bar = nullptr;
    QList<Hidden> m_hidden;
    QList<Margins> m_margins;
    QPointer<QMdiSubWindow> m_document;     ///< окно документа, развёрнутое на время
    QByteArray m_geometry, m_state;
    bool m_maximized = false;
    bool m_active = false;
    bool m_withBar = true;
};
