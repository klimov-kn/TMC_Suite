/// @file recentpanel.h
/// @brief Панель «Недавно открытые файлы»: стартовая страница TPL Designer и пустое окно программ просмотра.
///
/// Часть модуля «Общий слой интерфейса», библиотека `tmc_ui_base`. Панель только показывает список и
/// сообщает о щелчке; сам список хранит владелец (`TmcRecentFiles` или `RecentTasks`).
#pragma once

#include <QFrame>
#include <QStringList>

QT_BEGIN_NAMESPACE
class QLabel;
class QListWidget;
class QToolButton;
QT_END_NAMESPACE

/// @brief Список недавних файлов во всю ширину: имя, папка, дата. Щелчок по строке — открыть файл.
class RecentPanel : public QFrame
{
    Q_OBJECT
public:
    /// @param[in] parent  родитель
    explicit RecentPanel(QWidget *parent = nullptr);

    /// @brief Показывает список файлов.
    /// @param[in] files  полные пути, новые — первыми; исчезнувшие файлы показаны тусклым
    void setFiles(const QStringList &files);
    /// @brief Задаёт текст, который виден, пока список пуст.
    /// @param[in] ru  по-русски
    /// @param[in] en  по-английски
    void setEmptyText(const QString &ru, const QString &en);
    /// @brief Высота, при которой видны все строки списка.
    /// @return Размер, пиксели.
    QSize sizeHint() const override;

signals:
    /// @brief По строке щёлкнули (или нажали Enter): открыть файл.
    /// @param[in] path  полный путь
    void openRequested(const QString &path);
    /// @brief Нажат крестик строки: убрать файл из списка (сам файл остаётся на диске).
    /// @param[in] path  полный путь
    void removeRequested(const QString &path);
    /// @brief Нажато «Очистить список».
    void clearRequested();

protected:
    /// @brief Смена языка — тексты панели, смена размеров — высота списка.
    /// @param[in] e  событие
    /// @return Результат базового класса.
    bool event(QEvent *e) override;
    /// @brief Щелчок по крестику строки и клавиша Enter.
    /// @param[in] o  объект
    /// @param[in] e  событие
    /// @return true — событие обработано панелью.
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void retranslate();
    QStringList  m_files;
    QString      m_emptyRu, m_emptyEn;
    QLabel      *m_title = nullptr;
    QLabel      *m_empty = nullptr;
    QToolButton *m_clear = nullptr;
    QListWidget *m_list = nullptr;
};
