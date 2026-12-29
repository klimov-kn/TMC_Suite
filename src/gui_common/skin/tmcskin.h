// Оформление программ TMC Suite: тёмное, светлое или как в Windows.
//
// Выбор хранится там же, где язык: %APPDATA%\TMC_Suite_Qt\Common.ini, [UI] Theme = system | light | dark,
// и общий для всех программ. Цвета в коде записаны тёмными; светлые берутся из одной таблицы.

/// @file tmcskin.h
/// @brief Светлое и тёмное оформление: таблица цветов, стили, значки, рамка окна, пункт меню.
///
/// Часть модуля «Общий слой интерфейса», библиотека `tmc_i18n` (её берут все программы). Только поток интерфейса.
#pragma once

#include <QColor>
#include <QIcon>
#include <QObject>
#include <QString>

#include <functional>

QT_BEGIN_NAMESPACE
class QMenu;
class QPainter;
QT_END_NAMESPACE

namespace tmcskin {

/// Выбор пользователя.
enum class Mode { System, Light, Dark };

/// @brief Читает выбор из настроек; не записан — `System`.
Mode setting();
/// @brief Записывает выбор и сразу перекрашивает открытые окна.
void setSetting(Mode mode);
/// @brief Действует ли светлое оформление.
bool light();

/// @brief Цвет оформления по его тёмному значению.
/// @param[in] dark  цвет тёмной темы, 0xRRGGBB
/// @return В тёмной теме — он же; в светлой — пара из таблицы; нет пары — он же.
QColor color(QRgb dark);
/// @brief То же для готового цвета; прозрачность сохраняется.
QColor color(const QColor &dark);
/// @brief Цвет тёмной темы, которому соответствует показанный: его и записывают в настройки.
QColor origin(const QColor &shown);
/// @brief Цвет, запомненный при любой теме, — для действующей. Белый не меняется: его выбирают для кривых.
QColor current(const QColor &any);

/// @brief Перекрашивает таблицу стилей или размеченный текст с тёмными цветами `#rrggbb`.
/// @param[in] dark  исходный текст
/// @return Текст для действующего оформления.
QString css(const QString &dark);
/// @brief Дополнение к общей таблице стилей: поля ввода светлой темы — белые с чёрной рамкой.
/// @return Правила; в тёмной теме — пусто.
QString inputRules();

/// @brief Значок из `.svg`, который перекрашивается вместе с оформлением.
/// @param[in] off  файл обычного состояния
/// @param[in] on   файл включённого состояния; пусто — тот же
QIcon icon(const QString &off, const QString &on = QString());
/// @brief Значок, который рисует программа: после смены оформления он рисуется заново.
/// @param[in] draw  рисует значок на прозрачном квадрате; доводы — рисовальщик, сторона в точках, недоступен ли он
QIcon drawnIcon(std::function<void(QPainter &p, int side, bool disabled)> draw);
/// @brief Содержимое `.svg` в цветах действующего оформления.
QByteArray svg(const QString &path);

/// @brief Включает оформление: выбирает тему, ставит палитру и стили программы, следит за Windows.
/// @param[in] apply  ставит палитру и таблицу стилей приложения; зовётся и при каждой смене темы
void install(std::function<void()> apply);

/// @brief Подменю «Theme / Оформление» — в меню настроек рядом с языком.
QMenu *addThemeMenu(QMenu *parent);
/// @brief Подписи подменю на действующем языке.
void retranslate(QMenu *themeMenu);

/// Сообщает о смене оформления тем, кто хранит цвета у себя.
class Notifier : public QObject
{
    Q_OBJECT
signals:
    /// @brief Цвета сменились; палитра и стили уже новые.
    void changed();
};
/// @brief Единственный источник сигнала `changed`.
Notifier *notifier();

} // namespace tmcskin
