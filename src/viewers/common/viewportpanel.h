// viewportpanel.h — графики, картинка, данные и маркеры в окне «Параметры окна» (Viewport).
//
// Окно открывается правым щелчком внутри осей. Разметка его верхней части — из ресурсов
// Windows-версии; ниже этот класс ставит то, что раньше было разбросано по меню «Вид» и
// «Настройки»: дополнительные графики, вид фазы, маркеры, сохранение рисунка и данных.

/// @file viewportpanel.h
/// @brief Блок графиков в окне «Параметры окна» трёх вьюверов.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#viewport
#pragma once

#include <QImage>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <functional>

#include "chartexport.h"

QT_BEGIN_NAMESPACE
class QAction;
class QActionGroup;
class QDialog;
class QGroupBox;
class QWidget;
QT_END_NAMESPACE

struct MarkerGraph;

/// @brief Основной график активного документа: откуда брать картинку и числа.
struct ViewportGraph
{
    /// Весь рисунок вместе с подписями; пустой — документа нет.
    std::function<QImage()> image;
    /// Он же для SVG и PDF: как при печати, на белом фоне.
    std::function<VectorPicture()> vector;
    /// Построенные кривые и подписи осей.
    std::function<MarkerGraph()> graph;
    /// Путь документа: из него берутся папка и имя файла картинки.
    std::function<QString()> path;
};

/// @brief Записывает построенные кривые таблицей для редактора таблиц.
/// @param[in] g  график
/// @return Текст с табуляциями: у каждой видимой кривой два столбца — X и Y в единицах осей, первая
///         строка — подписи. Точка без значения — пустые ячейки.
QString graphAsText(const MarkerGraph &g);

/// @brief Блок графиков в окне «Параметры окна».
///
/// Команды хранятся как `QAction` (дети главного окна), но в меню их нет: при открытии окна из них
/// строятся кнопки, список и флажки. Кнопка команды работает как OK: поля окна применяются, окно
/// закрывается, команда выполняется для нового графика. Отмена не меняет ничего.
class ViewportPanel : public QObject
{
    Q_OBJECT

public:
    /// @brief Подключает блок к окну «Параметры окна» программы.
    /// @param[in] window  главное окно — владелец
    explicit ViewportPanel(QWidget *window);
    /// @brief Отключает блок.
    ~ViewportPanel() override;

    /// @brief Добавляет график в отдельном окне.
    /// @param[in] text  подпись кнопки (английская, перевод — по таблице)
    /// @param[in] name  имя объекта действия и кнопки
    /// @param[in] open  открывает окно
    void addChart(const QString &text, const char *name, std::function<void()> open);
    /// @brief Добавляет «Сохранить рисунок», «Копировать рисунок» и «Копировать данные» основного графика.
    /// @param[in] graph  источник; вызывается, только когда документ открыт
    void addGraphTools(const ViewportGraph &graph);
    /// @brief Добавляет готовые команды в ряд картинки и данных.
    /// @param[in] actions  команды; владелец — вызывающий
    void addTools(const QList<QAction *> &actions);
    /// График главного окна: название на двух языках (язык могут сменить при открытой программе) и переключатель.
    struct GraphKind
    {
        const char *ru, *en;    ///< названия, UTF-8
        const char *radio;      ///< имя переключателя «Y-scale» в окне
    };
    /// @brief Добавляет первой строкой блока список «График»: что от чего построено, простыми словами.
    ///
    /// Каждая строка связана с прежним переключателем «Y-scale»: выбор в списке нажимает его, нажатие переключателя
    /// меняет список.
    /// @param[in] items  графики в порядке показа
    void setGraphKinds(const QList<GraphKind> &items) { m_kinds = items; }
    /// @brief Добавляет список выбора: строка — действие группы.
    /// @param[in] label      подпись списка
    /// @param[in] group      взаимоисключающие действия; первое — обычный вид
    /// @param[in] radios     переключатели окна, при которых выбор виден на графике; если ни один не включён,
    ///                       при выборе необычного вида нажимается первый; пусто — не нужны
    /// @param[in] firstOnly  флажок, доступный только при первом действии; NULL — нет
    /// @param[in] sameRow    true — поставить в строку предыдущего списка: по высоте окну места мало
    void addChoice(const QString &label, QActionGroup *group, const QStringList &radios, QAction *firstOnly, bool sameRow = false);
    /// @brief Добавляет флажок.
    /// @param[in] action  действие с состоянием «включено»; владелец — вызывающий
    void addFlag(QAction *action);

    /// @brief Включает и выключает команды, которым нужен документ.
    /// @param[in] open  есть активное окно документа
    void setDocumentOpen(bool open);
    /// @brief Сообщает, что действие вызвано из окна «Параметры окна», а не само по себе.
    /// @return true — величину оси Y пользователь уже выбрал в том же окне.
    bool applying() const { return m_applying; }

    /// @brief Находит блок программы для окна диалога и ставит его; остальные окна не меняет.
    /// @param[in] dialog  построенное окно
    static void decorate(QDialog *dialog);
    /// @brief Окно закрыто кнопкой OK, поля применены (см. `TmcViewportAccepted`).
    static void accepted();

signals:
    /// @brief Строка состояния: что скопировано или куда записано.
    /// @param[in] text  текст на языке интерфейса
    void reported(const QString &text);

private:
    /// @brief Список выбора.
    struct Choice
    {
        /// Подпись.
        QString label;
        /// Действия.
        QActionGroup *group;
        /// Имена переключателей окна; пусто — нет.
        QStringList radios;
        /// Флажок, доступный только при первом действии; NULL — нет.
        QAction *firstOnly;
        /// Стоит в строке предыдущего списка.
        bool sameRow;
    };

    /// @brief Строит блок в окне.
    /// @param[in,out] dialog  окно «Параметры окна»
    void build(QDialog *dialog);
    /// @brief Строит рамку с кнопками команд, по три в ряд.
    /// @param[in] title    заголовок рамки
    /// @param[in] actions  команды
    /// @param[in] dialog   окно
    /// @return Рамка; принадлежит окну.
    QGroupBox *buttons(const QString &title, const QList<QAction *> &actions, QDialog *dialog);
    /// @brief Создаёт команду основного графика.
    /// @param[in] text  подпись
    /// @param[in] name  имя объекта
    /// @param[in] run   действие
    void addTool(const QString &text, const char *name, std::function<void()> run);
    /// @brief Спрашивает имя файла и записывает картинку.
    /// @param[in] graph  источник
    void saveImage(const ViewportGraph &graph);
    /// @brief Применяет список, флажки и выполняет нажатую команду.
    void apply();

    /// Главное окно.
    QWidget *m_window;
    /// Графики в отдельных окнах.
    QList<QAction *> m_charts;
    /// Картинка, данные, маркеры.
    QList<QAction *> m_tools;
    /// Графики главного окна: название и переключатель.
    QList<GraphKind> m_kinds;
    /// Списки выбора.
    QList<Choice> m_choices;
    /// Флажки.
    QList<QAction *> m_flags;
    /// Выбранное в открытом окне: выполняется после OK.
    QList<std::function<void()>> m_onAccept;
    /// Нажатая команда; NULL — окно закрыто обычной кнопкой OK.
    QPointer<QAction> m_pending;
    /// Идёт применение.
    bool m_applying = false;
};
