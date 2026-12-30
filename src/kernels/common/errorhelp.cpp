/// @file errorhelp.cpp
/// @brief Разбор сообщений ядра, проверка записи формул и поиск места ошибки в задании.
///
/// Ядро читает задание после препроцессора, поэтому в сообщении стоит уже раскрытый текст.
/// Здесь задание раскрывается так же (комментарии, склейка по `\\`, `#include`, `#define`),
/// но у каждого символа сохраняется строка и столбец исходного файла. Если место нельзя
/// определить однозначно, оно не показывается: неверная подсветка хуже её отсутствия.
#include "errorhelp.h"

#include "cp1251.h"          // чтение задания: CP1251 или UTF-8 (ядро TPL Designer)
#include "i18n/tmci18n.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace errorhelp {
namespace {

/// Предел раскрытого текста, символов: больше — место не ищется.
const int kMaxExpanded = 2000000;
/// Предел числа вставок `#include` (защита от кольца).
const int kMaxIncludes = 64;

/// @brief Короткая запись регулярного выражения.
QRegularExpression rx(const char *pattern)
{
    return QRegularExpression(QString::fromUtf8(pattern), QRegularExpression::DotMatchesEverythingOption);
}

/// @brief Символ идентификатора по правилам препроцессора.
bool isIdent(QChar c)
{
    const ushort u = c.unicode();
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_';
}

/// @brief Латинская буква.
bool isLatin(QChar c) { return isIdent(c) && !c.isDigit() && c != QLatin1Char('_'); }

// --- Текст задания с адресами символов ------------------------------------------------

/// Адрес символа в исходном файле.
struct Pos {
    int file = -1;
    int line = 0;       ///< с 0
    int col = 0;        ///< с 0
    bool operator==(const Pos &o) const { return file == o.file && line == o.line && col == o.col; }
};

/// Символ раскрытого текста.
struct Ch {
    QChar c;
    Pos   at;           ///< где символ написан
    Pos   call;         ///< имя макроса, из которого он получен (file == -1 — не из макроса)
    int   callLen = 0;
};
using Text = QVector<Ch>;

/// Макроопределение; тело хранит адреса.
struct Macro {
    int         record = 0;
    QString     name;
    QStringList params;
    Text        body;
    Pos         at;
    bool        valid = false;
};

/// Строка раскрытого задания.
struct Line {
    int     begin = 0, end = 0;     ///< границы в Source::text без крайних пробелов
    int     step = 0;               ///< номер шага; 0 — вне шага
    int     block = 0;              ///< номер блока #TOPOLOGY; 0 — вне блока
    QString section;                ///< `#PARM`, `#TOPOLOGY`, …
};

/// Раскрытое задание.
struct Source {
    QStringList          files;
    QVector<QStringList> lines;     ///< исходные строки каждого файла
    Text                 text;
    QVector<Line>        rows;
    QVector<Macro>       macros;
    QVector<QPair<Pos, QString>> badCalls;      ///< вызовы макросов с нехваткой параметров: место и имя
    QVector<QPair<Pos, QString>> includes;      ///< ненайденные вставки: место и имя
    bool ok = false;
};

QString toString(const Text &t, int from = 0, int to = -1)
{
    if (to < 0)
        to = t.size();
    QString s;
    s.reserve(to - from);
    for (int i = from; i < to; ++i)
        s += t[i].c;
    return s;
}

/// @brief Читает файл и делит на записи без комментариев (`!` — до конца строки).
bool loadRecords(const QString &path, Source *src, QVector<Text> *records)
{
    QString text;
    if (!tpl::readTplFileText(path, &text))
        return false;
    const int file = src->files.size();
    src->files << path;
    const QStringList lines = text.split(QLatin1Char('\n'));
    src->lines << lines;
    for (int n = 0; n < lines.size(); ++n) {
        const QString &s = lines[n];
        Text rec;
        int k = s.indexOf(QLatin1Char('!'));
        if (k < 0)
            k = s.size();
        rec.reserve(k + 1);
        for (int i = 0; i < k; ++i)
            rec << Ch{ s[i], Pos{ file, n, i }, Pos(), 0 };
        rec << Ch{ QLatin1Char('\n'), Pos{ file, n, k }, Pos(), 0 };
        records->append(rec);
    }
    return true;
}

/// @brief Склеивает записи, разорванные двумя обратными чертами.
void joinLines(QVector<Text> *records)
{
    QVector<Text> out;
    out.reserve(records->size());
    bool glue = false;
    for (Text &rec : *records) {
        int from = 0;
        if (glue) {
            from = out.last().size();
            out.last() += rec;
        } else {
            out << rec;
        }
        glue = false;
        Text &cur = out.last();
        for (int i = from; i + 1 < cur.size(); ++i) {
            if (cur[i].c == QLatin1Char('\\') && cur[i + 1].c == QLatin1Char('\\')) {
                Ch nl = cur[i];
                nl.c = QLatin1Char('\n');
                cur.resize(i);
                cur << nl;
                glue = true;
                break;
            }
        }
    }
    *records = out;
}

/// @brief Позиция директивы, за которой стоит пробел; -1 — нет.
int directive(const QString &s, const char *name)
{
    const QRegularExpressionMatch m = QRegularExpression(QLatin1String(name) + QLatin1String("[ \\t]")).match(s);
    return m.hasMatch() ? m.capturedStart() : -1;
}

/// @brief Вставляет содержимое `#include` из папки задания.
void insertIncludes(Source *src, QVector<Text> *records, const QString &dir)
{
    int budget = kMaxIncludes;
    for (int i = 0; i < records->size(); ++i) {
        const QString s = toString(records->at(i));
        const int p = directive(s, "#include");
        if (p < 0)
            continue;
        const QString name = s.mid(p + 9).section(QLatin1Char('\n'), 0, 0).trimmed();
        const Pos at = records->at(i)[p].at;
        QVector<Text> sub;
        QString path = QDir(dir).filePath(name);
        if (!QFileInfo(path).isFile()) {        // регистр имени на других системах
            for (const QString &e : QDir(dir).entryList(QDir::Files))
                if (e.compare(name, Qt::CaseInsensitive) == 0)
                    path = QDir(dir).filePath(e);
        }
        if (--budget < 0 || name.isEmpty() || !QFileInfo(path).isFile() || !loadRecords(path, src, &sub)) {
            src->includes << qMakePair(at, name);
            continue;
        }
        joinLines(&sub);
        QVector<Text> all = records->mid(0, i);
        all += sub;
        all += records->mid(i + 1);
        *records = all;
        --i;                                    // вложенные #include — тем же проходом
    }
}

/// @brief Разбирает `#define ИМЯ [п1; п2;] @ тело`.
Macro parseMacro(const Text &rec, int from, int record)
{
    Macro m;
    m.record = record;
    m.at = rec[from].at;
    const QString s = toString(rec, from);
    const int at = s.indexOf(QLatin1Char('@'));
    const QString head = s.mid(8, (at < 0 ? s.size() : at) - 8);
    const QStringList words = head.split(QRegularExpression(QStringLiteral("[\\s;]+")), Qt::SkipEmptyParts);
    m.name = words.value(0);
    m.params = words.mid(1);
    if (at < 0 || m.name.isEmpty())
        return m;
    int b = from + at + 1, e = rec.size();
    while (b < e && rec[b].c.isSpace())
        ++b;
    while (e > b && rec[e - 1].c.isSpace())
        --e;
    m.body = rec.mid(b, e - b);
    m.valid = true;
    return m;
}

/// @brief Подставляет один макрос в запись.
Text substitute(const Text &in, const Macro &m, Source *src)
{
    Text out;
    out.reserve(in.size() + m.body.size());
    int i = 0;
    while (i < in.size()) {
        if (!isIdent(in[i].c)) {
            out << in[i++];
            continue;
        }
        int j = i;
        while (j < in.size() && isIdent(in[j].c))
            ++j;
        if (toString(in, i, j) != m.name) {
            while (i < j)
                out << in[i++];
            continue;
        }
        const Pos call = in[i].call.file >= 0 ? in[i].call : in[i].at;
        const int callLen = in[i].call.file >= 0 ? in[i].callLen : j - i;

        // Фактические параметры: каждый до «;» вне круглых скобок.
        QVector<Text> args;
        int k = m.params.isEmpty() ? j : j + 1;
        bool bad = false;
        for (int a = 0; a < m.params.size() && !bad; ++a) {
            int depth = 0, b = k;
            for (;; ++k) {
                if (k >= in.size() || in[k].c == QLatin1Char('\n')) {
                    bad = true;
                    break;
                }
                const QChar c = in[k].c;
                if (c == QLatin1Char('('))
                    ++depth;
                else if (c == QLatin1Char(')'))
                    --depth;
                else if (c == QLatin1Char(';') && depth == 0)
                    break;
            }
            int e = k++;
            while (b < e && in[b].c.isSpace())
                ++b;
            while (e > b && in[e - 1].c.isSpace())
                --e;
            if (e - b >= 2 && in[b].c == QLatin1Char('(') && in[e - 1].c == QLatin1Char(')')) {
                ++b;        // внешние скобки параметра препроцессор убирает
                --e;
            }
            args << in.mid(b, e - b);
        }
        if (bad) {
            src->badCalls << qMakePair(call, m.name);
            while (i < j)
                out << in[i++];
            continue;
        }

        auto put = [&](Ch ch, bool own) {
            if (own || ch.call.file < 0) {
                ch.call = call;
                ch.callLen = callLen;
            }
            out << ch;
        };
        for (int b = 0; b < m.body.size();) {
            int e = b;
            while (e < m.body.size() && isIdent(m.body[e].c))
                ++e;
            if (e == b) {
                put(m.body[b++], true);
                continue;
            }
            const int arg = m.params.indexOf(toString(m.body, b, e));
            if (arg >= 0) {
                for (const Ch &ch : args[arg])
                    put(ch, false);
            } else {
                for (int q = b; q < e; ++q)
                    put(m.body[q], true);
            }
            b = e;
        }
        i = k;
    }
    return out;
}

/// @brief Имена (идентификаторы) записи.
QSet<QString> identifiers(const Text &t)
{
    QSet<QString> set;
    for (int i = 0; i < t.size();) {
        int j = i;
        while (j < t.size() && isIdent(t[j].c))
            ++j;
        if (j > i)
            set.insert(toString(t, i, j));
        i = qMax(j, i + 1);
    }
    return set;
}

/// @brief Читает задание и раскрывает макросы, сохраняя адреса символов.
Source readSource(const QString &path)
{
    Source src;
    QVector<Text> records;
    if (!loadRecords(path, &src, &records))
        return src;
    joinLines(&records);
    insertIncludes(&src, &records, QFileInfo(path).absolutePath());

    QVector<bool> isDefine(records.size(), false);
    for (int i = 0; i < records.size(); ++i) {
        const int p = directive(toString(records[i]), "#define");
        if (p < 0)
            continue;
        isDefine[i] = true;
        src.macros << parseMacro(records[i], p, i);
    }

    for (int i = 0; i < records.size(); ++i) {
        if (isDefine[i])
            continue;
        Text rec = records[i];
        if (!src.macros.isEmpty()) {
            // Порядок препроцессора: от последнего #define к первому, каждый действует ниже себя.
            QSet<QString> names = identifiers(rec);
            for (int d = src.macros.size() - 1; d >= 0; --d) {
                const Macro &m = src.macros[d];
                if (!m.valid || m.record >= i || !names.contains(m.name))
                    continue;
                rec = substitute(rec, m, &src);
                names = identifiers(rec);
                if (rec.size() > kMaxExpanded)
                    return src;
            }
        }
        src.text += rec;
        if (src.text.size() > kMaxExpanded)
            return src;
    }

    // Строки: номер шага, раздел, блок.
    int step = 0, block = 0;
    bool inStep = false;
    QString section;
    for (int b = 0; b < src.text.size();) {
        int e = b;
        while (e < src.text.size() && src.text[e].c != QLatin1Char('\n'))
            ++e;
        const int next = e + 1;
        while (b < e && src.text[b].c.isSpace())
            ++b;
        while (e > b && src.text[e - 1].c.isSpace())
            --e;
        if (b < e) {
            const QString s = toString(src.text, b, qMin(e, b + 40));
            if (s.startsWith(QLatin1String("#STEP"))) {
                ++step;
                inStep = true;
                section.clear();
            } else if (s.startsWith(QLatin1Char('#')) && !s.startsWith(QLatin1String("#END"))) {
                section = s.section(QRegularExpression(QStringLiteral("[\\s;]")), 0, 0);
            } else if (section == QLatin1String("#TOPOLOGY") && s.startsWith(QLatin1String("BLOCK "))) {
                block = s.mid(6).section(QLatin1Char(';'), 0, 0).trimmed().toInt();
            }
            Line row;
            row.begin = b;
            row.end = e;
            row.step = inStep ? step : 0;
            row.block = block;
            row.section = section;
            src.rows << row;
            if (s.startsWith(QLatin1String("END_B")))
                block = 0;
            if (s.startsWith(QLatin1String("#END"))) {
                section.clear();
                block = 0;
                if (s.startsWith(QLatin1String("#END_STEP")))
                    inStep = false;
            }
        }
        b = next;
    }
    src.ok = true;
    return src;
}

// --- Участок текста -> место в файле ---------------------------------------------------

/// @brief Участок раскрытого текста [b, e); b < 0 — нет.
struct Span {
    int b = -1, e = -1;
    bool found() const { return b >= 0 && e > b; }
};

/// @brief Заполняет место по адресу в файле и добавляет соседние строки.
Place makePlace(const Source &src, Pos at, int length, bool fromMacro)
{
    Place p;
    if (at.file < 0)
        return p;
    p.file = src.files[at.file];
    p.line = at.line + 1;
    p.column = length > 0 ? at.col : -1;
    p.length = qMax(0, length);
    p.fromMacro = fromMacro;
    const QStringList &lines = src.lines[at.file];
    for (int n = qMax(0, at.line - 1); n <= qMin(lines.size() - 1, at.line + 1); ++n)
        p.context << SourceLine{ n + 1, lines[n] };
    return p;
}

/// @brief Переводит участок раскрытого текста в место исходного файла.
///
/// Символы одной строки файла выделяются как есть; если участок собран макросом из
/// разных строк, показывается вызов этого макроса.
Place placeOf(const Source &src, Span s)
{
    if (!s.found())
        return {};
    while (s.b < s.e && src.text[s.b].c.isSpace())
        ++s.b;
    while (s.e > s.b && src.text[s.e - 1].c.isSpace())
        --s.e;
    if (!s.found())
        return {};
    auto sameLine = [&](auto get) {
        const Pos first = get(src.text[s.b]);
        for (int i = s.b; i < s.e; ++i) {
            const Pos q = get(src.text[i]);
            if (src.text[i].c.isSpace())
                continue;
            if (q.file != first.file || q.line != first.line)
                return false;
        }
        return true;
    };
    auto extent = [&](auto get, auto len) {
        int lo = INT_MAX, hi = -1;
        for (int i = s.b; i < s.e; ++i) {
            if (src.text[i].c.isSpace())
                continue;
            lo = qMin(lo, get(src.text[i]).col);
            hi = qMax(hi, get(src.text[i]).col + len(src.text[i]));
        }
        return qMakePair(lo, hi - lo);
    };
    const auto own = [](const Ch &c) { return c.at; };
    const auto outer = [](const Ch &c) { return c.call.file >= 0 ? c.call : c.at; };
    bool macro = false;
    for (int i = s.b; i < s.e; ++i)
        macro = macro || src.text[i].call.file >= 0;
    if (sameLine(own)) {
        const auto x = extent(own, [](const Ch &) { return 1; });
        Pos at = src.text[s.b].at;
        at.col = x.first;
        return makePlace(src, at, x.second, macro);
    }
    if (sameLine(outer)) {
        const auto x = extent(outer, [](const Ch &c) { return c.call.file >= 0 ? c.callLen : 1; });
        Pos at = outer(src.text[s.b]);
        at.col = x.first;
        return makePlace(src, at, x.second, true);
    }
    return {};
}

/// @brief Первая строка исходного текста многострочного участка.
Span firstLine(const Source &src, Span s)
{
    for (int i = s.b; i < s.e; ++i)
        if (src.text[i].c == QLatin1Char('\n'))
            return { s.b, i };
    return s;
}

/// @brief Текст для сравнения: без пробелов и без не-ASCII (их кодировка в сообщении может отличаться).
QString squeezed(const QString &s)
{
    QString out;
    for (QChar c : s)
        if (!c.isSpace() && c.unicode() < 128)
            out += c;
    return out;
}

/// @brief Все вхождения фрагмента в строках, подходящих по условию.
template <typename Accept>
QVector<Span> findFragment(const Source &src, const QString &fragment, Accept accept)
{
    QVector<Span> found;
    const QString want = squeezed(fragment);
    if (want.isEmpty())
        return found;
    QString hay;
    QVector<int> index;
    QSet<int> starts;                       // начала строк в сжатом тексте
    for (const Line &row : src.rows) {
        if (!accept(row))
            continue;
        starts.insert(hay.size());
        for (int i = row.begin; i < row.end; ++i) {
            if (src.text[i].c.isSpace() || src.text[i].c.unicode() >= 128)
                continue;
            hay += src.text[i].c;
            index << i;
        }
    }
    QVector<Span> inside;
    for (int p = hay.indexOf(want); p >= 0; p = hay.indexOf(want, p + 1)) {
        const Span s{ index[p], index[p + want.size() - 1] + 1 };
        (starts.contains(p) ? found : inside) << s;
    }
    return found.isEmpty() ? inside : found;    // начало строки надёжнее вхождения внутри
}

/// @brief Параметры строки: участки между «;» вне скобок после ключевого слова.
QVector<Span> parameters(const Source &src, Span line)
{
    QVector<Span> list;
    int b = line.b;
    while (b < line.e && isIdent(src.text[b].c))
        ++b;
    int depth = 0;
    for (int i = b; i <= line.e; ++i) {
        const QChar c = i < line.e ? src.text[i].c : QChar(QLatin1Char(';'));
        if (c == QLatin1Char('(') || c == QLatin1Char('[') || c == QLatin1Char('{'))
            ++depth;
        else if (c == QLatin1Char(')') || c == QLatin1Char(']') || c == QLatin1Char('}'))
            --depth;
        else if (c == QLatin1Char(';') && (depth == 0 || i == line.e)) {
            list << Span{ b, i };
            b = i + 1;
        }
    }
    return list;
}

/// @brief Первая несогласованная скобка участка; -1 — скобки сходятся.
///
/// При незакрытой скобке ядро не видит «;» внутри неё и сообщает о пропущенном разделителе.
/// Скобка ищется внутри параметров: следующий «;» — конец того, где её забыли закрыть.
int badBracket(const Source &src, Span s)
{
    QVector<int> open;
    for (int i = s.b; i < s.e; ++i) {
        const ushort c = src.text[i].c.unicode();
        if (c == '(' || c == '{' || c == '[') {
            open << i;
        } else if (c == ')' || c == '}' || c == ']') {
            const char pair = c == ')' ? '(' : c == '}' ? '{' : '[';
            if (open.isEmpty() || src.text[open.last()].c != QLatin1Char(pair))
                return i;
            open.removeLast();
        }
    }
    return open.isEmpty() ? -1 : open.last();
}

/// @brief Место несогласованной скобки участка с пояснением; не найдено — скобки сходятся.
Place bracketPlace(const Source &src, Span s)
{
    const int i = badBracket(src, s);
    if (i < 0)
        return {};
    Place p = placeOf(src, { i, i + 1 });
    p.bracket = p.found();
    const ushort c = src.text[i].c.unicode();
    p.note = c == '(' || c == '{' || c == '[' ? tmci18n::tr("Скобка не закрыта.", "The bracket is not closed.")
                                              : tmci18n::tr("Лишняя закрывающая скобка.", "Extra closing bracket.");
    return p;
}

/// Тексты ошибок вычислителя (libs/Expr/EXPREMSG.CPP): по ним делится сообщение `In{…}…{…}`.
const char kExprErrors[] =
    "overflow in function \\w+(?: \\(argument > 65536(?:\\)| or = pi/2))?|argument [A-Z0-9]+ ?(?:<=?|>) ?[01] \\(bad\\)|"
    "division by zero in x/y|x\\^y: x<0 with a fractional y, or 0\\^y with y<=0|abnormal \\w+|float overflow|overflow|"
    "bad return|bad parameter in =|unknown error of expression";

/// @brief Уточняет место внутри неверной формулы и добавляет пояснение.
Place refineFormula(const Source &src, Span formula, const QString &error)
{
    const QString text = toString(src.text, formula.b, formula.e);
    const bool syntax = error.startsWith(QLatin1String("abnormal")) || error.startsWith(QLatin1String("bad "));
    FormulaHint hint;
    if (syntax) {
        hint = checkFormula(text);
    } else {
        // Ошибка вычисления: функция или деление видны, только если они в формуле одни.
        const QString what = error.startsWith(QLatin1String("division")) ? QStringLiteral("/")
            : error.startsWith(QLatin1String("x^y")) ? QStringLiteral("^")
            : rx("(?:function|argument) (\\w+)").match(error).captured(1).toLower();
        if (!what.isEmpty() && text.count(what) == 1) {
            hint.pos = text.indexOf(what);
            hint.length = what.size();
        }
    }
    Place p;
    if (hint.found())
        p = placeOf(src, { formula.b + hint.pos, formula.b + hint.pos + hint.length });
    if (!p.found())
        p = placeOf(src, formula);
    p.note = hint.text;
    return p;
}

} // namespace

// --- Сообщение ядра ---------------------------------------------------------------------

Message parse(const QString &status)
{
    Message m;
    QString s = status.trimmed();
    static const QRegularExpression step(QStringLiteral("^Step:(\\d+);"));
    const QRegularExpressionMatch sm = step.match(s);
    if (sm.hasMatch()) {
        m.step = sm.captured(1).toInt();
        s = s.mid(sm.capturedLength()).trimmed();
    }
    if (s.isEmpty() || s.endsWith(QLatin1String("Error:no")))
        return m;
    // «Step:n;…» без Error:no — текст ошибки ядра; без номера шага ошибку выдаёт начало строки.
    static const QRegularExpression warning(QStringLiteral(
        "^WARNING|the SMATRIX window .* zero samples|is calculated at FREQ =|^Wideband: (?!error|no |not |can )|"
        "are not recorded|are preliminary|^Directional pattern window ends"));
    static const QRegularExpression error(QStringLiteral(
        "^(Error\\b|ERROR\\b|S-matrix\\b.*: |Calculated with errors|Calculated \\d+ of |Can't |can't |Exception|Export to Directional pattern error)"),
        QRegularExpression::DotMatchesEverythingOption);
    if (warning.match(s).hasMatch())
        m.kind = Kind::Warning;
    else if (sm.hasMatch() || error.match(s).hasMatch())
        m.kind = Kind::Error;
    else
        return m;
    m.text = s;
    static const QRegularExpression at(QStringLiteral("Error at step (\\d+) \\("));
    const QRegularExpressionMatch am = at.match(s);
    if (am.hasMatch())
        m.step = am.captured(1).toInt();
    return m;
}

// --- Проверка записи формулы ------------------------------------------------------------

FormulaHint checkFormula(const QString &f)
{
    using tmci18n::tr;
    const auto hint = [](int pos, int length, const QString &text) { return FormulaHint{ pos, length, text }; };
    const int n = f.size();

    for (int i = 0; i < n; ++i) {
        const QChar c = f[i];
        if (c == QLatin1Char(',') && i > 0 && i + 1 < n && f[i - 1].isDigit() && f[i + 1].isDigit())
            return hint(i, 1, tr("Дробная часть отделяется точкой, а не запятой.", "Use a point, not a comma, in decimal numbers."));
        if (c.unicode() >= 128 && c.isLetter())
            return hint(i, 1, tr("Русская буква «%1» — нужна латинская.", "The letter '%1' is not Latin.").arg(c));
        if (!c.isSpace() && !isIdent(c) && !QStringLiteral("=+-*/^(){};.").contains(c))
            return hint(i, 1, tr("Лишний знак «%1».", "Extra character '%1'.").arg(c));
    }

    QVector<int> open;
    for (int i = 0; i < n; ++i) {
        const QChar c = f[i];
        if (c == QLatin1Char('(') || c == QLatin1Char('{')) {
            open << i;
        } else if (c == QLatin1Char(')') || c == QLatin1Char('}')) {
            if (open.isEmpty())
                return hint(i, 1, tr("Лишняя закрывающая скобка.", "Extra closing bracket."));
            if ((f[open.last()] == QLatin1Char('(')) != (c == QLatin1Char(')')))
                return hint(i, 1, tr("Скобки разного вида.", "Brackets of different kinds."));
            open.removeLast();
        }
    }
    if (!open.isEmpty())
        return hint(open.last(), 1, tr("Скобка не закрыта.", "The bracket is not closed."));

    // Операторы return/if/while имеют свой порядок записи: дальше — только обычные формулы.
    static const QRegularExpression program(QStringLiteral("\\b(return|if|while)\\s*\\(|[{};]"));
    if (program.match(f).hasMatch())
        return {};

    static const QSet<QString> functions = { "abs", "exp", "log", "sin", "cos", "tan", "sqrt", "sinh", "cosh",
                                             "tanh", "asin", "acos", "atan", "log10" };
    enum Prev { Start, Operand, Operator, Function } prev = Start;
    int prevPos = 0;
    for (int i = 0; i < n;) {
        const QChar c = f[i];
        if (c.isSpace()) {
            ++i;
            continue;
        }
        const QString noSign = tr("Между частями формулы нет знака действия.", "An operator is missing between two parts.");
        if (c.isDigit() || c == QLatin1Char('.')) {
            if (prev == Operand)
                return hint(i, 1, noSign);
            static const QRegularExpression number(QStringLiteral("\\G(?:\\d+\\.?\\d*|\\.\\d+)(?:e[+-]?\\d+)?"));
            const QRegularExpressionMatch m = number.match(f, i);
            if (!m.hasMatch())
                return hint(i, 1, tr("Число записано неверно.", "The number is wrong."));
            int j = i + m.capturedLength();
            if (j < n && (isIdent(f[j]) || f[j] == QLatin1Char('.'))) {
                int e = j;
                while (e < n && (isIdent(f[e]) || f[e] == QLatin1Char('.')))
                    ++e;
                static const QRegularExpression bigE(QStringLiteral("\\GE[+-]?\\d"));
                if (bigE.match(f, j).hasMatch())
                    return hint(j, 1, tr("Порядок числа пишется маленькой буквой e: 1.5e9.", "Write the exponent with a small e: 1.5e9."));
                return hint(i, e - i, tr("Число записано неверно, или пропущен знак действия.", "The number is wrong or an operator is missing."));
            }
            prev = Operand;
            prevPos = i;
            i = j;
        } else if (isLatin(c) || c == QLatin1Char('_')) {
            int j = i;
            while (j < n && isIdent(f[j]))
                ++j;
            const QString name = f.mid(i, j - i);
            if (prev == Operand)
                return hint(i, j - i, noSign);
            int k = j;
            while (k < n && f[k].isSpace())
                ++k;
            const bool call = k < n && f[k] == QLatin1Char('(');
            if (functions.contains(name)) {
                if (!call)
                    return hint(i, j - i, tr("После имени функции нужны скобки: %1(…).", "The function needs brackets: %1(...).").arg(name));
                prev = Function;
            } else if (name.size() > 1) {
                return hint(i, j - i, tr("Имя «%1» программе неизвестно.", "The name '%1' is unknown.").arg(name));
            } else {
                prev = Operand;
            }
            prevPos = i;
            i = j;
        } else if (c == QLatin1Char('(')) {
            if (prev == Operand)
                return hint(i, 1, noSign);
            prev = Start;
            prevPos = i++;
        } else if (c == QLatin1Char(')')) {
            if (prev == Start)
                return hint(prevPos, i - prevPos + 1, tr("Скобки пустые.", "The brackets are empty."));
            if (prev == Operator)
                return hint(prevPos, 1, tr("После знака действия ничего нет.", "Nothing follows the operator."));
            prev = Operand;
            prevPos = i++;
        } else {
            const bool sign = c == QLatin1Char('+') || c == QLatin1Char('-');
            if (prev == Start && !sign)
                return hint(i, 1, tr("Перед знаком действия ничего нет.", "Nothing precedes the operator."));
            if (prev == Operator && !sign)
                return hint(prevPos, i - prevPos + 1, tr("Два знака действия подряд.", "Two operators in a row."));
            prev = Operator;
            prevPos = i++;
        }
    }
    if (prev == Operator)
        return hint(prevPos, 1, tr("После знака действия ничего нет.", "Nothing follows the operator."));
    return {};
}

// --- Место в задании --------------------------------------------------------------------

static Place locateIn(const Source &src, const Message &message)
{
    const QString &t = message.text;
    if (message.kind == Kind::None || t.isEmpty() || src.files.isEmpty())
        return {};
    QRegularExpressionMatch m;

    // Препроцессор: места известны ещё до раскрытия макросов.
    if ((m = rx("can't open include file (.+)$").match(t)).hasMatch()) {
        const QString name = QFileInfo(QDir::fromNativeSeparators(m.captured(1).trimmed())).fileName();
        for (const auto &inc : src.includes)
            if (inc.second.endsWith(name, Qt::CaseInsensitive) && !name.isEmpty())
                return makePlace(src, inc.first, 0, false);
        return {};
    }
    if ((m = rx("in: #define\\s+([^\\s;@]+)").match(t)).hasMatch()) {
        for (const Macro &d : src.macros)
            if (d.name == m.captured(1))
                return makePlace(src, d.at, 0, false);
        return {};
    }
    if ((m = rx("Redefined (\\S+)").match(t)).hasMatch()) {
        int seen = 0;
        for (const Macro &d : src.macros)
            if (d.name == m.captured(1) && ++seen == 2)
                return makePlace(src, d.at, 0, false);
        return {};
    }
    if ((m = rx("^(?!.*recursive).*\\(macro ([^)]+)\\)").match(t)).hasMatch())
    {
        for (const auto &c : src.badCalls)
            if (c.second == m.captured(1))
                return makePlace(src, c.first, c.second.size(), false);
        return {};
    }
    if (rx("Missing separator( or mac name)?$").match(t).hasMatch() && t.contains(QLatin1String("prepr"))) {
        for (const Macro &d : src.macros)
            if (!d.valid)
                return makePlace(src, d.at, 0, false);
        return {};
    }
    if (!src.ok)
        return {};

    // Шаг из сообщения; если он не указан, подходят все шаги.
    int step = message.step;
    if ((m = rx("in (\\d+) step").match(t)).hasMatch())
        step = m.captured(1).toInt();
    // Проверка всего задания называет строку сама; по тексту уточняется только место внутри неё.
    const bool exact = message.row >= 0 && message.row < src.rows.size() && !message.rowText.isEmpty()
        && squeezed(toString(src.text, src.rows[message.row].begin, src.rows[message.row].end)) == squeezed(message.rowText);
    const Span ownRow = exact ? Span{ src.rows[message.row].begin, src.rows[message.row].end } : Span();
    const auto orRow = [&](const Place &p) { return p.found() || !exact ? p : placeOf(src, ownRow); };
    const auto inStep = [&](const Line &row) {
        if (!exact)
            return step == 0 || row.step == step;
        const int n = int(&row - src.rows.constData());
        return n >= message.row && n <= qMax(message.row, message.rowEnd);
    };
    // Без номера шага место показывается, только если оно в задании одно.
    const auto pick = [&](const QVector<Span> &list) {
        Span s;
        if (list.size() == 1 || (step > 0 && !list.isEmpty()))
            s = list.first();
        return s;
    };
    const auto linesOf = [&](const QString &section, const QRegularExpression &start) {
        QVector<Span> list;
        for (const Line &row : src.rows)
            if (inStep(row) && (section.isEmpty() || row.section == section)
                && start.match(toString(src.text, row.begin, row.end)).hasMatch())
                list << Span{ row.begin, row.end };
        return list;
    };
    const auto keyword = [&](const char *section, const QString &word) {
        return pick(linesOf(QLatin1String(section),
                            QRegularExpression(QLatin1Char('^') + QRegularExpression::escape(word) + QStringLiteral("(\\s|;|$)"))));
    };

    // Формула: In{строка}ошибка{формула}, In{строка}{формула}ошибка, In{формула}ошибка; r=…
    const QString err = QLatin1String(kExprErrors);
    if ((m = QRegularExpression(QStringLiteral("In ?\\{(.*)\\}(%1)\\{(.*)\\}\\s*$").arg(err),
                                QRegularExpression::DotMatchesEverythingOption).match(t)).hasMatch()
        || (m = QRegularExpression(QStringLiteral("In ?\\{(.*)\\}\\{(?<f>.*)\\}(?<e>%1)\\s*$").arg(err),
                                   QRegularExpression::DotMatchesEverythingOption).match(t)).hasMatch()) {
        const bool second = !m.captured(QStringLiteral("e")).isEmpty();
        const QString error = second ? m.captured(QStringLiteral("e")) : m.captured(2);
        const QString formula = squeezed(second ? m.captured(QStringLiteral("f")) : m.captured(3));
        const Span whole = pick(findFragment(src, m.captured(1), inStep));
        if (!whole.found())
            return orRow({});
        for (int b = whole.b; b < whole.e;) {
            Span line = firstLine(src, { b, whole.e });
            for (const Span &p : parameters(src, line))
                if (squeezed(toString(src.text, p.b, p.e)) == formula)
                    return refineFormula(src, p, error);
            b = line.e + 1;
        }
        return placeOf(src, firstLine(src, whole));
    }
    if ((m = QRegularExpression(QStringLiteral("In ?\\{(.*)\\}(%1); r=").arg(err),
                                QRegularExpression::DotMatchesEverythingOption).match(t)).hasMatch()
        || (m = rx("(?:Error in eps expression|in (?:signal )?expression) \\{(.*)\\} for block (\\d+)").match(t)).hasMatch()) {
        const int block = m.captured(2).toInt();    // у первого вида здесь текст ошибки -> 0
        const QVector<Span> list = findFragment(src, m.captured(1), [&](const Line &row) {
            return inStep(row) && row.block > 0 && (block == 0 || row.block == block);
        });
        if (list.isEmpty() || (list.size() > 1 && !exact))
            return orRow({});
        return refineFormula(src, list.first(), block ? QString() : m.captured(2));
    }

    // Блок: BLOCK n и вид величины.
    if ((m = rx("(?:BLOCK|[Bb]lock)\\s+(-?\\d+)|(?:BLOCK|block)(\\d+)").match(t)).hasMatch()) {
        const int block = qAbs((m.captured(1).isEmpty() ? m.captured(2) : m.captured(1)).toInt());
        const QString head = QStringLiteral("^BLOCK\\s+%1\\s*;").arg(block);
        const QVector<Span> heads = linesOf(QStringLiteral("#TOPOLOGY"), QRegularExpression(head));
        const QVector<Span> links = linesOf(QStringLiteral("#LINK_LIST"),
                                            QRegularExpression(QStringLiteral("^T\\s+%1\\s*;").arg(block)));
        if (exact && rx("[Dd]ublicated|absent in|Missing string|number at").match(t).hasMatch())
            return placeOf(src, ownRow);
        if (t.contains(QLatin1String("Dublicated")))
            return heads.size() > 1 && step > 0 ? placeOf(src, heads[1]) : Place();
        if (t.contains(QLatin1String("dublicated")))
            return links.size() > 1 && step > 0 ? placeOf(src, links[1]) : Place();
        if (rx("absent in #TOPOLOGY|section [xy]0 must be|Very big [xy]0").match(t).hasMatch())
            return placeOf(src, pick(links));
        if (t.contains(QLatin1String("absent in #LINK_LIST")) || t.contains(QLatin1String("Missing string")))
            return placeOf(src, pick(heads));

        const Span at = exact ? ownRow : pick(heads);
        if (!at.found())
            return {};
        Span shape = exact ? ownRow : Span();                                 // первая строка фигуры после BLOCK n;
        for (const Line &row : src.rows)
            if (!exact && row.begin > at.b && row.block == block) {
                shape = { row.begin, row.end };
                break;
            }
        if (!shape.found())
            return placeOf(src, at);
        // Номера параметров: 0 — среда или тип, 1–2 — первая пара границ, 3–4 — вторая.
        const QVector<Span> p = parameters(src, shape);
        const bool input = toString(src.text, shape.b, shape.e).startsWith(QLatin1String("INPUT_"));
        const bool polygon = toString(src.text, shape.b, shape.e).startsWith(QLatin1String("POLYGON"));
        int a = -1, b = -1;
        if (rx("Tmin|FImin|FImax").match(t).hasMatch()) {
            a = 3; b = 4;
        } else if (rx("Rmin|Rmax").match(t).hasMatch()) {
            a = 1; b = 2;
        } else if (rx("[XY]m(in|ax)").match(t).hasMatch() && !polygon) {
            const bool first = input || rx("Xm(in|ax)").match(t).hasMatch();
            a = first ? 1 : 3;
            b = a + 1;
        } else if (rx("signal file|the phase").match(t).hasMatch()) {
            a = b = t.contains(QLatin1String("the phase")) ? 6 : 5;
        } else if (rx("input epsilon|parameter W").match(t).hasMatch()) {
            a = b = 7;
        } else if (rx("must be only|first parameters|diel\\.data|bad type of the file|non-authorized").match(t).hasMatch()) {
            a = b = 0;
        }
        // Круг: X и Y в сообщении — уже не параметры, а его габариты; выделяется вся строка.
        const bool circle = toString(src.text, shape.b, shape.e).startsWith(QLatin1String("CIRC"));
        if (circle && rx("[XY]m(in|ax)").match(t).hasMatch())
            a = -1;
        if (a >= 0 && b < p.size()) {
            const Place exact = placeOf(src, { p[a].b, p[b].e });
            if (exact.found())
                return exact;
        }
        return placeOf(src, shape);
    }

    // Ядро не назвало строку: место показывается, если скобки не сходятся ровно в одной строке шага.
    if (t.endsWith(QLatin1String("Missing separator ;"))) {
        Span bad;
        int count = 0;
        for (const Line &row : src.rows)
            if (inStep(row) && badBracket(src, { row.begin, row.end }) >= 0) {
                bad = { row.begin, row.end };
                ++count;
            }
        return orRow(count == 1 ? bracketPlace(src, bad) : Place());
    }

    // Датчик по имени.
    if ((m = rx("[Ss]ensor (\\S+?):? (?:is outside|touches|of the kernel|\\d+ of)").match(t)).hasMatch())
        return placeOf(src, pick(linesOf(QStringLiteral("#OUTPUT"),
            QRegularExpression(QStringLiteral("^SENSOR\\w*\\s+%1\\s*;").arg(QRegularExpression::escape(m.captured(1)))))));

    // Строка целиком в фигурных скобках.
    if ((m = rx("(?:In ?|in |at |keyword |longer than \\d+ characters: |filename |: |^)\\{(.*?)(?:\\.\\.\\.)?\\}"
                "(?:$|[,;:]| must| in | use|use | the | Tmin| \\{)").match(t)).hasMatch()) {
        const Span s = pick(findFragment(src, m.captured(1), inStep));
        if (s.found()) {
            if (t.contains(QLatin1String("Missing separator"))) {
                const Place bracket = bracketPlace(src, s);
                if (bracket.found())
                    return bracket;
            }
            return placeOf(src, firstLine(src, s));
        }
    }

    // Раздел #PARM: по величине в сообщении.
    if (t.contains(QLatin1String("#PARM"))) {
        static const struct { const char *pattern, *word; } parm[] = {
            { "missing ", "#PARM" }, { "Delta\\(", "DELTA" }, { "Freq\\(", "FREQ" }, { "Tmin\\(|time interval", "TIME" },
            { "Xmin\\(", "X_MIN" }, { "Ymin\\(", "Y_MIN" } };
        for (const auto &p : parm)
            if (rx(p.pattern).match(t).hasMatch())
                return orRow(placeOf(src, keyword("#PARM", QLatin1String(p.word))));
    }
    if (rx("^(?:Error ?: )*SMATRIX|the window is required|differs from FREQ|the SMATRIX window").match(t).hasMatch())
        return placeOf(src, keyword("#OUTPUT", QStringLiteral("SMATRIX")));
    if (rx("Missing section").match(t).hasMatch())
        return placeOf(src, pick(linesOf(QString(), QRegularExpression(QStringLiteral("^#STEP")))));
    return orRow({});
}

Place locate(const QString &tplPath, const Message &message)
{
    if (message.kind == Kind::None || message.text.isEmpty() || !QFileInfo(tplPath).isFile())
        return {};
    return locateIn(readSource(tplPath), message);
}

QVector<Found> locateAll(const QString &tplPath, const QVector<Message> &messages)
{
    QVector<Found> list;
    if (messages.isEmpty())
        return list;
    const Source src = readSource(tplPath);
    QSet<QString> seen;
    const auto add = [&](const Message &m, const Place &p) {
        const QString key = p.found() ? p.file + QLatin1Char('|') + QString::number(p.line) : m.text;
        if (seen.contains(key))
            return;
        seen.insert(key);
        list << Found{ m, p };
    };
    for (const Message &m : messages)
        add(m, locateIn(src, m));
    if (!messages.first().prepr)
        return list;

    // Препроцессор остановился на первой ошибке; остальные его ошибки видны по тексту.
    const auto also = [&](const QString &text, const Pos &at, int length) {
        Message m;
        m.kind = Kind::Error;
        m.text = text;
        m.prepr = true;
        add(m, makePlace(src, at, length, false));
    };
    for (const auto &inc : src.includes)
        also(QStringLiteral("can't open include file %1").arg(inc.second), inc.first, 0);
    QSet<QString> names;
    for (const Macro &d : src.macros) {
        if (!d.valid)
            also(QStringLiteral("Missing separator in: #define %1").arg(d.name), d.at, 0);
        else if (names.contains(d.name))
            also(QStringLiteral("Redefined %1").arg(d.name), d.at, 0);
        names.insert(d.name);
    }
    for (const auto &c : src.badCalls)
        also(QStringLiteral("Fact parameters: a parameter or ';' is missing (macro %1)").arg(c.second), c.first, c.second.size());
    std::stable_sort(list.begin(), list.end(), [&](const Found &a, const Found &b) {
        if (a.place.file != b.place.file)
            return src.files.indexOf(a.place.file) < src.files.indexOf(b.place.file);
        return a.place.line < b.place.line;
    });
    return list;
}

} // namespace errorhelp
