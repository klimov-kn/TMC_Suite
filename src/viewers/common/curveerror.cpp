// Почему кривая не построена — описание в curveerror.h.
/// @file curveerror.cpp
/// @brief Реализация `curveerror.h`.
#include "curveerror.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include "i18n/tmci18n.h"

namespace tmcerr {

namespace {

using tmci18n::tr;

/// Разобранная подпись.
struct Caption
{
    Reason  reason = Reason::Unknown;
    QString object;     ///< имя файла или формула
    QString cause;      ///< причина, которую назвал расчёт диаграммы
    bool    braces = false;     ///< формула записана в двойных скобках
};

/// @brief Разбирает подпись. Файл на диске не проверяется: у чтения причина — `NotFound`.
Caption parse(const QString &caption)
{
    struct Prefix { const char *text; Reason reason; };
    // Более длинное начало — раньше своего короткого.
    static const Prefix known[] = {
        {"Error_file_name_too_long", Reason::NameTooLong},
        {"Error_expression_double_braces_write_one_pair_{...}_", Reason::Formula},
        {"Error_expression_absent_or_bad_file_name_", Reason::Formula},
        {"Error_expression_different_freq_array_", Reason::Grid},
        {"Error_expression_memory_allocation_error_", Reason::Memory},
        {"Error_when_read_file_", Reason::NotFound},
        {"Error_when_read_", Reason::NotFound},
    };
    Caption c;
    for (const Prefix &p : known) {
        const QString start(p.text);
        if (!caption.startsWith(start))
            continue;
        c.reason = p.reason;
        c.object = caption.mid(start.size());
        c.braces = caption.contains(QLatin1String("_double_braces_"));
        const qsizetype cause = p.reason == Reason::NotFound ? c.object.indexOf(QLatin1String(":_")) : -1;
        if (cause >= 0) {
            c.cause = c.object.mid(cause + 2).trimmed();
            c.object.truncate(cause);
            c.reason = Reason::Pattern;
        }
        break;
    }
    return c;
}

/// Пояснение к причине, которую назвал расчёт диаграммы (`c2DArray`).
struct PatternHelp
{
    const char *pattern;    ///< регулярное выражение исходного текста
    const char *brief[2];
    const char *meaning[2];
    const char *fix[2];
};

/// Подстановки: %1 — номер или другое значение из сообщения.
const PatternHelp kPattern[] = {
    {"^Error when read Frequence",
     {"в файле нет частоты", "no frequency in the file"},
     {"В начале файла должна стоять частота, а там что-то другое. Скорее всего, это не файл поля для диаграммы, или он записан не до конца.",
      "The file should begin with the frequency, but something else is there. It is probably not a field file for a pattern, or it was not written to the end."},
     {"Проверьте, что в документе указан файл .dat, который ядро записало для диаграммы направленности. Если файл тот, выполните расчёт ещё раз.",
      "Check that the document names the .dat file written by the kernel for the directional pattern. If it is the right file, run the calculation again."}},
    {"^Error when read Number of emitter",
     {"в файле нет числа точек", "no number of points in the file"},
     {"После частоты в файле должно стоять число точек, в которых записано поле. Его нет или оно испорчено.",
      "After the frequency the file should give the number of points where the field is recorded. It is missing or damaged."},
     {"Выполните расчёт задания ещё раз. Если файл правили вручную, проверьте его вторую строку.",
      "Run the calculation again. If the file was edited by hand, check its second line."}},
    {"^Error when read Number of emitter = (-?\\d+) < 1",
     {"в файле нет точек поля", "no field points in the file"},
     {"В файле указано число точек %1, а нужна хотя бы одна.", "The file states %1 points, at least one is needed."},
     {"Проверьте в задании линию, по которой строится диаграмма: на неё не попал ни один узел сетки.",
      "Check the line for the pattern in the task: no grid node falls on it."}},
    {"^Error when read Expression for Directional pattern",
     {"в файле нет формулы излучателя", "no emitter formula in the file"},
     {"Не прочитана строка с формулой диаграммы одного излучателя.", "The line with the pattern formula of one emitter was not read."},
     {"Выполните расчёт задания ещё раз. Если файл правили вручную, верните эту строку.",
      "Run the calculation again. If the file was edited by hand, restore this line."}},
    {"^Number of emitter N = (-?\\d+) does not match the size",
     {"файл записан не до конца", "the file is incomplete"},
     {"В начале файла обещано точек: %1, но сам файл для них слишком короткий.", "The beginning of the file promises %1 points, but the file is too short for them."},
     {"Если расчёт ещё идёт, подождите: диаграмма появится сама. Если он прерван, выполните его ещё раз и проверьте свободное место на диске.",
      "If the calculation is still running, wait: the pattern will appear by itself. If it was interrupted, run it again and check the free disk space."}},
    {"^Error when read emitter N (\\d+)",
     {"не прочитана точка %1", "point %1 was not read"},
     {"Строка файла для точки %1 испорчена, или файл на ней обрывается.", "The file line for point %1 is damaged, or the file ends there."},
     {"Если расчёт ещё идёт, подождите. Иначе выполните его ещё раз.", "If the calculation is still running, wait. Otherwise run it again."}},
    {"^Emitter N (\\d+) .*not a finite number",
     {"в точке %1 не число", "not a number at point %1"},
     {"В точке %1 вместо поля записано nan или inf. Так бывает, когда поле при расчёте неограниченно выросло.",
      "At point %1 the file holds nan or inf instead of a field value. This happens when the field grew without limit in the calculation."},
     {"Откройте сигнал .t этого задания в TMCROS: если он растёт, сначала исправьте само задание. Чаще всего помогает меньший шаг сетки; проверьте также параметры плазмы и поглотителя.",
      "Open the .t signal of this task in TMCROS: if it grows, correct the task itself first. A smaller grid step helps most often; also check the plasma and absorber parameters."}},
    {"^Directional pattern is identically zero",
     {"диаграмма равна нулю", "the pattern is zero"},
     {"Файл прочитан, но диаграмма по нему равна нулю под всеми углами: на линии, где записано поле, его нет.",
      "The file was read, but its pattern is zero at every angle: there is no field on the line where it was recorded."},
     {"Проверьте, что волна успевает дойти до этой линии за время расчёта и что вход возбуждается. Поле видно в FieldView.",
      "Check that the wave reaches this line within the calculation time and that the port is excited. FieldView shows the field."}},
    {"^Error when calculate expression.*?\\{(.*)\\}",
     {"ошибка в формуле излучателя", "error in the emitter formula"},
     {"Формула диаграммы одного излучателя не вычисляется: %1.", "The pattern formula of one emitter cannot be calculated: %1."},
     {"Исправьте формулу в файле данных или выполните расчёт ещё раз: ядро запишет её заново.",
      "Correct the formula in the data file or run the calculation again: the kernel will write it anew."}},
    {"^Error Number of angle = (-?\\d+)",
     {"слишком мало углов", "too few angles"},
     {"Для диаграммы нужно хотя бы два угла, а получилось %1.", "A pattern needs at least two angles, there are %1."},
     {"Увеличьте диапазон оси X в окне «Параметры окна» (Ctrl+H).", "Widen the X axis range in the Viewport window (Ctrl+H)."}},
    {"^Error when allocation memory",
     {"не хватило памяти", "out of memory"},
     {"Для расчёта диаграммы не хватило памяти.", "There was not enough memory to calculate the pattern."},
     {"Закройте другие программы и откройте документ ещё раз.", "Close other programs and open the document again."}},
    {"output data file|temporary data file|Output [Ff]ile name",
     {"не пишется временный файл", "the temporary file is not written"},
     {"Рядом с файлом данных программа создаёт временный файл, и записать его не удалось.",
      "The program creates a temporary file next to the data file, and it could not be written."},
     {"Проверьте, что в эту папку можно писать и на диске есть место. Папку с диска только для чтения или из архива скопируйте на обычный диск.",
      "Check that this folder is writable and the disk has free space. Copy a folder from a read-only disk or an archive to an ordinary disk."}},
    {"^Input file name is too long",
     {"слишком длинный путь", "the path is too long"},
     {"Путь к файлу длиннее, чем допускает программа.", "The path to the file is longer than the program allows."},
     {"Переложите задание в папку с коротким путём.", "Move the task to a folder with a shorter path."}},
    {"optimization file|required directional pattern",
     {"не прочитана требуемая диаграмма", "the required pattern was not read"},
     {"Не прочитан файл с требуемой диаграммой, с которой сравнивается расчётная.", "The file with the required pattern, which the calculated one is compared with, was not read."},
     {"Проверьте имя этого файла и что в нём не меньше двух углов.", "Check the name of this file and that it holds at least two angles."}},
};

/// @brief Находит пояснение к причине из расчёта диаграммы.
/// @param[in]  cause  текст `c2DArray::GetError()`
/// @param[out] value  значение для подстановки
const PatternHelp *patternHelp(const QString &cause, QString *value)
{
    const PatternHelp *best = nullptr;
    for (const PatternHelp &h : kPattern) {
        const QRegularExpressionMatch m = QRegularExpression(QString::fromLatin1(h.pattern)).match(cause);
        // Уточнённый текст с числом важнее общего начала.
        if (m.hasMatch() && (!best || m.lastCapturedIndex() > 0)) {
            best = &h;
            *value = m.captured(1);
            if (m.lastCapturedIndex() > 0)
                break;
        }
    }
    return best;
}

/// @brief Текст таблицы на языке интерфейса с подставленным значением.
QString pick(const char *const (&text)[2], const QString &value)
{
    QString s = tr(text[0], text[1]);
    return s.contains(QLatin1String("%1")) ? s.arg(value) : s;
}

/// @brief Имена файлов того же вида в папке, где искали файл.
QString neighbours(const QFileInfo &file)
{
    const QString suffix = file.suffix();
    if (suffix.isEmpty() || !file.dir().exists())
        return QString();
    QStringList names = file.dir().entryList({QStringLiteral("*.") + suffix}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    names.removeAll(file.fileName());
    if (names.isEmpty())
        return tr("В этой папке нет ни одного файла .%1.", "There is not a single .%1 file in this folder.").arg(suffix);
    const int most = 6;
    const qsizetype more = names.size() - most;
    QString list = names.mid(0, most).join(QStringLiteral(", "));
    if (more > 0)
        list += tr(" и ещё %1", " and %1 more").arg(more);
    return tr("В этой папке есть: %1.", "This folder has: %1.").arg(list);
}

/// @brief Причина чтения без пояснений программы: уточняется по файлу на диске.
Reason state(const QFileInfo &file)
{
    if (!file.exists() || !file.isFile())
        return Reason::Absent;
    if (file.size() == 0)
        return Reason::Empty;
    QFile f(file.filePath());
    return f.open(QIODevice::ReadOnly) ? Reason::NotFound : Reason::Locked;
}

/// @brief Имя файла без папки; у формулы — она сама.
QString shortName(const QString &object)
{
    return object.startsWith(QLatin1Char('{')) ? object : QFileInfo(object).fileName();
}

} // namespace

bool isError(const QString &caption)
{
    return caption.startsWith(QLatin1String("Error_"));
}

QString brief(const QString &caption)
{
    const Caption c = parse(caption);
    const QString name = shortName(c.object);
    switch (c.reason) {
    case Reason::Pattern: {
        QString value;
        const PatternHelp *h = patternHelp(c.cause, &value);
        return h ? name + QStringLiteral(": ") + pick(h->brief, value) : tr("Нет данных: %1", "No data: %1").arg(name);
    }
    case Reason::NameTooLong:
        return tr("Слишком длинный путь к файлу", "The file path is too long");
    case Reason::Formula:
        return tr("Ошибка в формуле %1", "Error in formula %1").arg(name);
    case Reason::Grid:
        return tr("Разные точки в файлах %1", "Different points in the files of %1").arg(name);
    case Reason::Memory:
        return tr("Не хватило памяти: %1", "Out of memory: %1").arg(name);
    case Reason::Unknown:
        return caption;
    default:
        return tr("Нет данных: %1", "No data: %1").arg(name);
    }
}

Report explain(const Fault &fault)
{
    const Caption c = parse(fault.caption);
    const QString name = shortName(c.object);
    const QFileInfo file(fault.file);
    Report r;
    r.reason = c.reason;
    r.brief = brief(fault.caption);
    r.message = c.cause.isEmpty() ? QString(fault.caption).replace(QLatin1Char('_'), QLatin1Char(' ')) : c.cause;
    QString what;
    const auto put = [&](const QString &title, const QString &meaning, const QString &fix) {
        what = title;
        r.meaning = meaning;
        r.fix = fix;
    };

    if (c.reason == Reason::NotFound || c.reason == Reason::Pattern) {
        r.path = QDir::toNativeSeparators(file.absoluteFilePath());
        const Reason now = state(file);
        QString value;
        const PatternHelp *help = c.reason == Reason::Pattern ? patternHelp(c.cause, &value) : nullptr;
        // Состояние файла важнее слов программы: «не открылся» и «нет частоты» у пустого и пропавшего файла значат одно.
        if (now != Reason::NotFound || !help)
            r.reason = now;
        switch (r.reason) {
        case Reason::Absent:
            put(tr("нет файла", "no file"),
                tr("Файла «%1» нет там, где его ищет документ. Обычно это значит, что задание ещё не рассчитано, либо файл переименован или перенесён.",
                   "The file \"%1\" is not where the document looks for it. Usually the task has not been calculated yet, or the file was renamed or moved.").arg(name),
                tr("Выполните расчёт задания: кривая появится сама. Если файл лежит в другом месте, исправьте его имя в документе (меню «Настройки» → «Редактор»).",
                   "Run the calculation of the task: the curve will appear by itself. If the file is elsewhere, correct its name in the document (menu Config → Editor)."));
            r.note = neighbours(file);
            break;
        case Reason::Empty:
            put(tr("файл пуст", "the file is empty"),
                tr("Файл «%1» создан, но в нём ничего нет. Расчёт только начался или был прерван.",
                   "The file \"%1\" exists but holds nothing. The calculation has just begun or was interrupted.").arg(name),
                tr("Если ядро считает, подождите: кривая появится сама. Иначе выполните расчёт ещё раз.",
                   "If the kernel is calculating, wait: the curve will appear by itself. Otherwise run the calculation again."));
            break;
        case Reason::Locked:
            put(tr("файл не открывается", "the file cannot be opened"),
                tr("Файл «%1» есть, но Windows не даёт его прочитать: он занят другой программой или на него нет прав.",
                   "The file \"%1\" exists, but Windows does not let it be read: another program holds it or access is denied.").arg(name),
                tr("Закройте программу, которая держит файл, и проверьте права на папку.", "Close the program that holds the file and check the permissions of the folder."));
            break;
        case Reason::Pattern:
            put(pick(help->brief, value), pick(help->meaning, value), pick(help->fix, value));
            break;
        default:
            put(tr("в файле нет нужных данных", "the file lacks the needed data"),
                fault.wanted.isEmpty()
                    ? tr("Файл «%1» открывается, но данных для этой кривой в нём нет.", "The file \"%1\" opens but holds no data for this curve.").arg(name)
                    : tr("Файл «%1» открывается, но в нём нет данных: %2.", "The file \"%1\" opens but has no data for: %2.").arg(name, fault.wanted),
                tr("Проверьте номер порта и тип волны этой кривой в документе (меню «Настройки» → «Редактор») и что вид файла подходит программе. Если расчёт ещё идёт, подождите.",
                   "Check the port number and the mode of this curve in the document (menu Config → Editor) and that the file type suits the program. If the calculation is running, wait."));
        }
    } else if (c.reason == Reason::NameTooLong) {
        put(tr("слишком длинный путь", "the path is too long"),
            tr("Папка документа вместе с именем файла данных длиннее, чем допускает программа.", "The document folder together with the data file name is longer than the program allows."),
            tr("Переложите задание в папку с коротким путём.", "Move the task to a folder with a shorter path."));
    } else if (c.reason == Reason::Formula && c.braces) {
        put(tr("лишние скобки в формуле", "extra braces in the formula"),
            tr("Формула кривой записана в двойных фигурных скобках: %1. Нужна одна пара.", "The curve formula is written in double braces: %1. One pair is needed.").arg(name),
            tr("Уберите лишние скобки в документе: было {{…}}, должно быть {…}.", "Remove the extra braces in the document: {{…}} should be {…}."));
    } else if (c.reason == Reason::Formula) {
        put(tr("ошибка в формуле", "error in the formula"),
            tr("В формуле %1 не найдено имя файла данных, или оно записано неверно.", "The formula %1 has no data file name, or the name is written incorrectly.").arg(name),
            tr("Проверьте запись: формула целиком стоит в фигурных скобках, имя каждого файла — в квадратных, все скобки закрыты.",
               "Check the notation: the whole formula is in braces, each file name is in square brackets, all brackets are closed."));
    } else if (c.reason == Reason::Grid) {
        put(tr("файлы формулы не совпадают по точкам", "the files of the formula have different points"),
            tr("В формуле %1 участвуют файлы, у которых разное число точек или разные частоты (моменты времени). Складывать и вычитать их по точкам нельзя.",
               "The formula %1 uses files with different numbers of points or different frequencies (moments of time). They cannot be combined point by point.").arg(name),
            tr("Рассчитайте эти задания с одинаковым шагом и одинаковым диапазоном по оси X.", "Calculate these tasks with the same step and the same range of the X axis."));
    } else if (c.reason == Reason::Memory) {
        put(tr("не хватило памяти", "out of memory"), tr("Для кривой %1 не хватило памяти.", "There was not enough memory for the curve %1.").arg(name),
            tr("Закройте другие программы и откройте документ ещё раз.", "Close other programs and open the document again."));
    } else {
        put(tr("ошибка", "error"), tr("Для этого сообщения пояснения пока нет.", "There is no explanation for this message yet."), QString());
    }
    r.title = tr("Кривая %1: %2", "Curve %1: %2").arg(QString::number(fault.curve + 1), what);
    return r;
}

} // namespace tmcerr
