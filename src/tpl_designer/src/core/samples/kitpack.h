/// @file kitpack.h
/// @brief Комплекты заданий библиотеки образцов: чтение файла комплекта и запись его в папку.
///
/// Комплект — набор готовых `.tpl` одного исследования (волноводные узлы, ЭПР, георадар…) с
/// паспортом, картинками и пакетным файлом, который считает весь набор. Файл `*.tkit`: строка `TMCKIT1`,
/// длина манифеста (uint32, младший байт первый), манифест JSON и блоки; манифест и блоки сжаты как в `qCompress`.
///
/// Часть ядра редактора заданий (`tpl_core`), зависит только от Qt6::Core.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-samples
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace tpl::samples {

/// Папка заданий внутри комплекта.
struct KitGroup {
    QString dir;     ///< имя папки в `tasks/`
    QString text;    ///< что в ней посчитано
    int count = 0;   ///< число заданий
    int seconds = 0; ///< измеренное время расчёта, с; 0 — не измерялось
};

/// Строка таблицы результатов.
struct KitResult {
    QString label;  ///< величина
    QString video;  ///< число, показанное в ролике; пусто — в ролике его не было
    QString kernel; ///< число, полученное расчётом заданий комплекта
};

/// Комплект: паспорт и указатель на файлы внутри `*.tkit`.
struct Kit {
    QString path;    ///< файл комплекта
    QString id;      ///< короткое имя
    QString folder;  ///< имя папки, в которую комплект записывается
    QString kernels; ///< ядра: "H", "X" или "HX"
    QString title;   ///< название
    QString summary; ///< короткое описание
    QString view;    ///< в каких программах смотреть результаты
    QString note;    ///< замечание; может быть пустым
    QVector<KitGroup> groups;  ///< папки заданий
    QVector<KitResult> rows;   ///< главные результаты
    QStringList tasks;         ///< задания в порядке расчёта: "H;tasks/папка/имя.tpl;имя.s"
    int pictures = 0;          ///< число картинок: 0 — обложка, 1 — график

    /// Сжатый кусок файла комплекта.
    struct Block {
        qint64 offset = 0; ///< от начала файла комплекта
        qint64 size = 0;   ///< длина, байт
        bool eps = false;  ///< распределение ε, записанное разностями
    };
    /// Файл внутри комплекта.
    struct File {
        QString path;      ///< путь внутри папки комплекта
        int block = 0;     ///< номер куска
        qint64 offset = 0; ///< место внутри распакованного куска
        qint64 size = 0;   ///< длина, байт
    };
    QVector<Block> blocks;     ///< куски файла комплекта
    QVector<File> files;       ///< файлы комплекта
    QVector<int> pictureBlock; ///< номера кусков картинок на выбранном языке
};

/// @brief Читает паспорта всех комплектов папки; тексты — на действующем языке (`tpl::english`).
/// @param[in] dir  папка с файлами `*.tkit`; по умолчанию — ресурс программы.
/// @return Комплекты в порядке файла `order.txt`; не упомянутые в нём — следом. Повреждённые файлы пропускаются.
QVector<Kit> loadKits(const QString &dir = QStringLiteral(":/kits"));

/// @brief Возвращает картинку комплекта.
/// @param[in] k      комплект.
/// @param[in] index  номер картинки: 0 — обложка, 1 — график.
/// @return Картинка PNG; пусто, если её нет.
QByteArray kitPicture(const Kit &k, int index);

/// @brief Записывает комплект в папку: задания, вспомогательные файлы, паспорт `README.txt`,
///        список `tasks.txt` и пакетные файлы `run_all.bat`/`.ps1` (Windows) и `run_all.sh` (Linux, macOS).
/// @param[in] k       комплект.
/// @param[in] dir     папка; создаётся. Прежние файлы комплекта перезаписываются, посчитанное остаётся.
/// @param[in] binDir  папка программ пакета — записывается в пакетные файлы.
/// @param[in] group   если не пусто — только файлы папки `tasks/<group>`, без паспорта и пакетных файлов.
/// @return Пустая строка — записано; иначе текст ошибки.
QString writeKit(const Kit &k, const QString &dir, const QString &binDir, const QString &group = {});

/// @brief Составляет паспорт комплекта обычным текстом (для `README.txt`).
/// @param[in] k  комплект.
/// @return Текст на действующем языке.
QString kitReadme(const Kit &k);

/// @brief Возвращает команду расчёта всего комплекта для текущей системы.
/// @param[in] dir  папка, в которую записан комплект; пусто — команда без пути.
/// @return `run_all.bat` (Windows) или `sh run_all.sh`.
QString kitRunCommand(const QString &dir = {});

/// @brief Переводит секунды в короткую запись: «40 с», «12 мин», «1,5 ч».
/// @param[in] seconds  время, с.
/// @return Текст на действующем языке.
QString kitTime(int seconds);

} // namespace tpl::samples
