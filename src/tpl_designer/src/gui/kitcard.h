/// @file kitcard.h
/// @brief Карточка комплекта заданий: картинки, состав, результаты, сохранение набора в папку.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса. Комплект считают не из окна, а
/// пакетным файлом, который записывается вместе с заданиями (`tpl::samples::writeKit`).
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-samples
#pragma once

#include "kitpack.h"
#include "project.h"

#include <QByteArray>
#include <QMap>
#include <QPixmap>
#include <QWidget>

QT_BEGIN_NAMESPACE
class QComboBox;
class QGroupBox;
class QLabel;
QT_END_NAMESPACE

/// @brief Содержимое карточки комплекта; прокрутку даёт `SamplesPage`.
class KitCard : public QWidget
{
    Q_OBJECT
public:
    /// @brief Строит пустую карточку.
    /// @param[in] parent  родительский виджет.
    explicit KitCard(QWidget *parent = nullptr);

    /// @brief Показывает комплект.
    /// @param[in] k  комплект; копируется.
    void setKit(const tpl::samples::Kit &k);

signals:
    /// @brief Открыть одно задание комплекта в мастере.
    /// @param[in] p           прочитанное задание.
    /// @param[in] companions  файлы `.sig` и `.eps`, лежащие рядом: имя -> байты.
    void openRequested(const tpl::Project &p, const QMap<QString, QByteArray> &companions);

protected:
    /// @brief Подгоняет картинки под новую ширину.
    /// @param[in] e  событие изменения размера.
    void resizeEvent(QResizeEvent *e) override;

private:
    /// @brief Спрашивает папку, записывает комплект и показывает команду запуска.
    void onSave();
    /// @brief Читает выбранное задание и испускает `openRequested`.
    void onOpen();
    /// @brief Заполняет список заданий выбранной папки.
    void fillTasks();
    /// @brief Масштабирует картинки по ширине карточки.
    void fitPictures();

    /// Показанный комплект.
    tpl::samples::Kit m_kit;
    /// Картинки в исходном размере: обложка и график.
    QPixmap m_pix[2];
    /// Название.
    QLabel *m_title = nullptr;
    /// Строка сведений: раздел, число заданий, ядра, время.
    QLabel *m_meta = nullptr;
    /// Обложка и график.
    QLabel *m_pic[2] = {nullptr, nullptr};
    /// Короткое описание.
    QLabel *m_summary = nullptr;
    /// Как посчитать набор.
    QLabel *m_how = nullptr;
    /// Таблица результатов.
    QLabel *m_rows = nullptr;
    /// Состав набора по папкам.
    QLabel *m_groups = nullptr;
    /// Где смотреть результаты и замечание.
    QLabel *m_view = nullptr;
    /// Рамка графика (скрыта, если графика нет).
    QGroupBox *m_plotBox = nullptr;
    /// Папка заданий и задание для открытия в редакторе.
    QComboBox *m_group = nullptr, *m_task = nullptr;
};
