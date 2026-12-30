// echoseries.h — серия файлов .t расчёта ЭПР.

/// @file echoseries.h
/// @brief Поиск файлов ЭПР по имени одного из них, чтение и пересчёт изменившихся.
///
/// Часть модуля «Вьювер TMC_DN». Файлы только читаются. Имена, которые понимает программа (`<цель>` —
/// любое имя):
/// - `<цель>_a30.t`, `<цель>_a12p5.t`, `<цель>_am15.t` — углы 30°, 12,5°, -15° (поворот по шагам в TPL Designer);
/// - `<цель>_03000.t` — угол 30° в сотых долях градуса, ровно пять цифр (комплект «ЭПР и радиолокационный портрет»);
/// - `<цель>_f3p5.t` — отдельная частота 3,5 ГГц; сама частота берётся из файла;
/// - `<цель>.t` — без угла.
///
/// Пустая сцена: `<цель>_ref.t` или `<начало имени цели>_ref.t`, иначе `empty.t` в той же папке, в `calib`
/// или в соседней `calib`.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#echo
#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include "echotools.h"

/// @brief Имя файла серии, разобранное на части.
struct EchoName
{
    /// Имя цели.
    QString target;
    /// Угол поворота, градусы; NaN — в имени его нет.
    double angle = 0;
};

/// @brief Разбирает имя файла серии.
/// @param[in] stem  имя файла без папки и расширения
/// @return Цель и угол.
EchoName echoName(const QString &stem);

/// @brief ЭПР одной цели.
struct EchoTarget
{
    /// Имя цели.
    QString name;
    /// Папка с файлами.
    QString folder;
    /// Папка пустой сцены.
    QString emptyFolder;
    /// Имя пустой сцены.
    QString emptyName;
    /// Файл пустой сцены без расширения; пусто — его нет.
    QString emptyFile;
    /// Файлы углов без расширения, столько же, сколько углов; у угла с несколькими частотами — первый.
    QStringList files;
    /// Углы по возрастанию, градусы; у цели без углов — одно значение NaN.
    std::vector<double> angle;
    /// Частоты по возрастанию, ГГц.
    std::vector<double> freq;
    /// Погонная ЭПР, м: первый индекс — угол, второй — частота; NaN — значения нет.
    std::vector<std::vector<double>> sigma;
    /// Ширина входа, м.
    double width = 0;
    /// Расчётные частоты импульса, ГГц: наименьшая и наибольшая; 0 — в файлах не указаны.
    double low = 0, high = 0;
    /// true — файлы одночастотные.
    bool singleTone = false;
    /// Файлов, запись которых короче или длиннее пустой сцены: ещё считаются или посчитаны иначе.
    int unfinished = 0;
    /// Файлов другого вида: нет входа, другая ширина входа, нет пустой сцены на этой частоте.
    int unusable = 0;
};

/// @brief Набор целей и их файлы.
///
/// @note Потоки: все методы — из потока интерфейса; файлы читаются в нескольких рабочих потоках внутри `refresh()`.
class EchoSeries
{
public:
    /// @brief Итог добавления.
    enum Result
    {
        /// Цели добавлены.
        Added,
        /// Пустая сцена не найдена: её нужно указать.
        NeedsEmpty,
        /// В файле нет сигналов входа с шириной и частотой.
        NotEcho
    };

    /// @brief Добавляет цель выбранного файла и остальные цели этой папки с той же пустой сценой.
    /// @param[in] path   любой файл серии, в том числе пустая сцена
    /// @param[in] empty  файл пустой сцены; пусто — найти по именам. Если задан, добавляется одна цель
    /// @return Итог; при ошибке набор не меняется. Уже открытая цель заменяется.
    Result add(const QString &path, const QString &empty = QString());
    /// @brief Назначает цели другую пустую сцену.
    /// @param[in] index  номер цели
    /// @param[in] empty  файл пустой сцены
    /// @return false — в файле нет сигналов входа; набор не изменён.
    bool setEmpty(qsizetype index, const QString &empty);
    /// @brief Вычисляет отпечаток файлов набора: имена, размеры, время записи.
    /// @return Отпечаток, не 0.
    size_t stamp() const;
    /// @brief Перечитывает изменившиеся файлы и пересчитывает ЭПР.
    void refresh();
    /// @brief Возвращает цели.
    /// @return Цели в порядке добавления.
    const QList<EchoTarget> &targets() const { return m_targets; }

private:
    /// @brief Файл серии в папке.
    struct File
    {
        /// Полный путь.
        QString path;
        /// Разобранное имя.
        EchoName name;
        /// Размер, байт.
        qint64 size = 0;
        /// Время записи.
        QDateTime time;
    };
    /// @brief Прочитанный файл.
    struct Loaded
    {
        /// Размер прочитанного файла, байт.
        qint64 size = -1;
        /// Время записи прочитанного файла.
        QDateTime time;
        /// Частота входа, Гц.
        double freq = 0;
        /// Ширина входа, м.
        double width = 0;
        /// Длительность записи, с.
        double duration = 0;
        /// Расчётные частоты импульса, Гц; 0 — не указаны.
        double low = 0, high = 0;
        /// Импульс.
        bool wideband = false;
        /// Сигналы входа прочитаны.
        bool valid = false;
        /// Частоты, Гц.
        tmcecho::Values grid;
        /// Коэффициент отражения на этих частотах.
        tmcecho::Spectrum reflection;
    };

    /// @brief Перечисляет файлы `.t` папки.
    /// @param[in] folder  папка
    /// @return Файлы по имени.
    static QList<File> list(const QString &folder);
    /// @brief Ищет пустую сцену цели.
    /// @param[in]  folder  папка цели
    /// @param[in]  files   её файлы
    /// @param[in]  target  имя цели
    /// @param[out] where   папка пустой сцены
    /// @return Имя пустой сцены; пусто — не найдена.
    static QString findEmpty(const QString &folder, const QList<File> &files, const QString &target, QString *where);
    /// @brief Читает файл и считает коэффициент отражения.
    /// @param[in] file  файл
    /// @param[in] grid  частоты импульса; пусто — выбрать по самому файлу
    /// @return Прочитанное.
    static Loaded load(const File &file, const tmcecho::Values &grid);
    /// @brief Читает изменившиеся файлы в несколько потоков.
    /// @param[in] files  файлы
    /// @param[in] grid   частоты импульса; пусто — своя сетка у каждого файла
    void loadAll(const QList<File> &files, const tmcecho::Values &grid);
    /// @brief Пересчитывает одну цель.
    /// @param[in,out] t        цель
    /// @param[in]     files    файлы её папки
    /// @param[in]     empties  файлы папки пустой сцены
    void rebuild(EchoTarget &t, const QList<File> &files, const QList<File> &empties);

    /// Цели.
    QList<EchoTarget> m_targets;
    /// Прочитанные файлы по полному пути.
    QHash<QString, Loaded> m_loaded;
};
