/// @file startwindow.h
/// @brief Стартовое окно TPL Designer: четыре карточки действий, работа в процессе и недавние задания.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса. Страница стека окна
/// из `main.cpp`; сама ничего не открывает — только испускает сигналы.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-windows
#pragma once

#include <QWidget>

class RecentPanel;
QT_BEGIN_NAMESPACE
class QFrame;
class QLabel;
QT_END_NAMESPACE

/// Стартовый экран: создать задание, открыть существующее, взять готовое.
///
/// Библиотека образцов открывается третьей карточкой (см. SamplesPage).
/// @brief Страница выбора действия: «Создать», «Открыть», «Взять образец», «Вспомогательные файлы».
///
/// Создаётся в `main.cpp` (заново при смене языка); владелец — стек страниц оболочки.
/// Связи сигналов с мастером и библиотекой ставит `main.cpp`.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-windows
class StartWindow : public QWidget
{
    Q_OBJECT
public:
    /// @brief Строит заголовок, четыре карточки и подпись об авторстве ядер.
    /// @param[in] parent  родительский виджет; `nullptr` — без родителя.
    explicit StartWindow(QWidget *parent = nullptr);

    /// @brief Перечитывает список недавних заданий.
    void refreshRecent();
    /// @brief Показывает полоску «Сейчас в работе» с кнопкой «Продолжить».
    /// @param[in] title    имя задания; пусто — полоски нет
    /// @param[in] unsaved  есть ли несохранённые правки
    void setCurrentTask(const QString &title, bool unsaved);

signals:
    /// Начать новое задание в мастере (кнопка «Создать»).
    void createRequested();

    /// Открыть готовый .tpl и продолжить работу в тех же вкладках мастера.
    void openRequested();

    /// Открыть библиотеку образцов.
    void samplesRequested();

    /// Открыть мастерскую вспомогательных файлов (.sig и .eps).
    void filesRequested();
    /// @brief Щёлкнули по недавнему заданию.
    /// @param[in] path  путь к .tpl
    void recentRequested(const QString &path);
    /// @brief «Продолжить»: вернуться к заданию, которое сейчас в работе.
    void continueRequested();
    /// @brief В строке поиска шаблонов нажали Enter или кнопку.
    /// @param[in] text  что искать
    void searchRequested(const QString &text);

private:
    RecentPanel *m_recent = nullptr;
    QFrame *m_current = nullptr;
    QLabel *m_currentText = nullptr;
};
