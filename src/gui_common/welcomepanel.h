/// @file welcomepanel.h
/// @brief Пустое окно программы: кнопка «Открыть файл», подсказка о перетаскивании и недавние файлы.
///
/// Часть модуля «Общий слой интерфейса», библиотека `tmc_ui_base`. Лежит поверх пустой области
/// документов и исчезает, как только открыт документ.
#pragma once

#include <QWidget>

#include <functional>

QT_BEGIN_NAMESPACE
class QLabel;
class QMdiArea;
class QPushButton;
QT_END_NAMESPACE
class RecentPanel;

/// @brief Начальный экран программы с окнами документов.
class WelcomePanel : public QWidget
{
    Q_OBJECT
public:
    /// @param[in] area    область документов (владелец)
    /// @param[in] browse  окно выбора файла (команда File → Open)
    WelcomePanel(QMdiArea *area, std::function<void()> browse);
    /// @brief Показывает недавние файлы.
    /// @param[in] files  полные пути, новые — первыми
    void setFiles(const QStringList &files);

signals:
    /// @brief Выбран файл из списка. Подаётся из цикла событий: слот может открывать окна.
    void openRequested(const QString &path);
    /// @brief Файл надо убрать из списка.
    void removeRequested(const QString &path);
    /// @brief Список надо очистить.
    void clearRequested();

protected:
    /// @brief Смена языка — тексты.
    bool event(QEvent *e) override;
    /// @brief Размер области и окна документов: показать или убрать панель.
    bool eventFilter(QObject *watched, QEvent *e) override;

private:
    /// @brief Показывает панель, если видимых документов нет, и ставит её посередине.
    void refresh();
    void retranslate();

    QMdiArea *m_area;
    QLabel *m_hint;
    QPushButton *m_open;
    RecentPanel *m_list;
};
