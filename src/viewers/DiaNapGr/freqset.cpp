// Набор файлов многочастотного расчёта — описание в freqset.h.
/// @file freqset.cpp
/// @brief Разбор имён `<имя>_<частота>MHz.DAT` и запись документа со всеми частотами.
///
/// Часть модуля «Вьювер TMC_DN». Описание функций — в `freqset.h`.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#frequencies
#include "freqset.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

#include "i18n/tmci18n.h"

namespace {

/// @brief Разбирает имя файла одной частоты.
/// @param[in] name  имя без папки
/// @return Совпадение: 1 — имя расчёта, 2 — частота, МГц, 3 — знаки после точки.
QRegularExpressionMatch parse(const QString &name)
{
    static const QRegularExpression form(QStringLiteral("^(.+)_(\\d+(?:\\.(\\d+))?)MHz\\.dat$"),
                                         QRegularExpression::CaseInsensitiveOption);
    return form.match(name);
}

/// @brief Имена файлов из строк кривых документа.
/// @param[in] text  документ
/// @return Первое слово каждой строки, кроме настроек и пояснений.
QStringList curveFiles(const QByteArray &text)
{
    QStringList out;
    for (const QByteArray &line : text.split('\n')) {
        const QByteArray t = line.simplified();
        if (!t.isEmpty() && t[0] != '#' && t[0] != '!')
            out << QString::fromLocal8Bit(t.left(t.indexOf(' ') < 0 ? t.size() : t.indexOf(' ')));
    }
    return out;
}

} // namespace

QList<FrequencyFile> frequencyFiles(const QString &path)
{
    const QFileInfo chosen(path);
    const QRegularExpressionMatch own = parse(chosen.fileName());
    QList<FrequencyFile> out;
    if (!own.hasMatch())
        return out;
    for (const QString &name : chosen.dir().entryList(QDir::Files)) {
        const QRegularExpressionMatch m = parse(name);
        if (m.hasMatch() && m.captured(1).compare(own.captured(1), Qt::CaseInsensitive) == 0
            && m.capturedLength(3) == own.capturedLength(3))
            out << FrequencyFile{name, m.captured(2).toDouble()};
    }
    std::sort(out.begin(), out.end(), [](const FrequencyFile &a, const FrequencyFile &b) { return a.mhz < b.mhz; });
    return out;
}

QString writeFrequencyDocument(const QString &path, const QList<FrequencyFile> &files, QString *error)
{
    QStringList names;
    QByteArray text = "#TMCGROTS\n#nXType 1\n#Xmin -180\n#Xmax 180\n#nAFlagX 1\n#nAFlagY 1\n";
    for (const FrequencyFile &f : files) {
        if (f.name.contains(QRegularExpression(QStringLiteral("[\\s!#]")))) {
            *error = tmci18n::tr("В имени файла есть пробел, «!» или «#», документ TMC_DN таких имён не допускает:\n%1",
                                 "The file name contains a space, \"!\" or \"#\"; a TMC_DN document does not allow such names:\n%1").arg(f.name);
            return QString();
        }
        names << f.name;
        text += f.name.toLocal8Bit() + ' ' + QByteArray::number(f.mhz / 1000, 'g', 12) + "GHz 1 1 1 1 1\n";
    }
    const QDir dir = QFileInfo(path).dir();
    const QString base = parse(QFileInfo(path).fileName()).captured(1) + QStringLiteral("_all");
    for (int n = 1;; ++n) {
        const QString file = dir.filePath(base + (n > 1 ? QString::number(n) : QString()) + QStringLiteral(".dop"));
        QFile f(file);
        if (f.exists()) {
            // Документ мог быть настроен пользователем: подходящий открывается как есть, чужой не трогается.
            if (f.open(QIODevice::ReadOnly) && curveFiles(f.readAll()) == names)
                return file;
            continue;
        }
        if (f.open(QIODevice::WriteOnly) && f.write(text) == text.size() && f.flush())
            return file;
        *error = tmci18n::tr("Не удалось записать документ:\n%1", "Cannot write the document:\n%1").arg(QDir::toNativeSeparators(file));
        return QString();
    }
}
