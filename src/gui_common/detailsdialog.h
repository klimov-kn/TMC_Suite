/// @file detailsdialog.h
/// @brief Окно с подробностями ошибки: общий вид для ядер и программ просмотра.
///
/// Тексты готовит программа, здесь только показ, список и копирование.
#pragma once

#include <QDialog>

QT_BEGIN_NAMESPACE
class QLabel;
class QListWidget;
class QPushButton;
QT_END_NAMESPACE

/// @brief Окно ошибки: исходное сообщение, описание, что сделать, место.
///
/// Наследник отдаёт содержимое через `page()`; пустые поля страницы не показываются. Одна ошибка
/// показывается сразу, несколько — ещё и нумерованным списком сверху.
class DetailsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit DetailsDialog(QWidget *parent = nullptr);

protected:
    /// Одно сообщение; тексты — на языке интерфейса.
    struct Page {
        QString brief;              ///< строка списка ошибок, без номера
        QString window;             ///< заголовок окна
        QString title;              ///< крупная строка вверху
        bool    warning = false;    ///< true — предупреждение: жёлтое, а не красное
        QString message;            ///< исходный текст программы
        QString meaning;            ///< описание
        QString fix;                ///< что сделать
        QString placeTitle;         ///< заголовок места; пусто — место не показывается
        QString code;               ///< место, HTML моноширинным шрифтом
        QString note;               ///< замечание под местом
        QString folder;             ///< папка для кнопки «Открыть папку»; пусто — кнопки нет
        QString copy;               ///< текст для буфера обмена
    };

    /// @brief Готовит страницу.
    /// @param[in] index  номер с 0
    virtual Page page(int index) const = 0;
    /// @brief Задаёт число страниц и показывает одну из них.
    /// @param[in] count    число страниц, не меньше 1
    /// @param[in] current  показываемая страница, с 0
    void setPages(int count, int current);

private:
    void showPage();

    int          m_count = 0;
    int          m_current = 0;
    QString      m_copy;
    QString      m_folder;
    QLabel      *m_title = nullptr;
    QLabel      *m_message = nullptr;
    QLabel      *m_meaningTitle = nullptr;
    QLabel      *m_meaning = nullptr;
    QLabel      *m_fixTitle = nullptr;
    QLabel      *m_fix = nullptr;
    QLabel      *m_placeTitle = nullptr;
    QLabel      *m_code = nullptr;
    QLabel      *m_note = nullptr;
    QLabel      *m_listTitle = nullptr;
    QListWidget *m_list = nullptr;
    QPushButton *m_open = nullptr;
};
