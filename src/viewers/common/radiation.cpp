// Излучённая мощность — описание в radiation.h.
/// @file radiation.cpp
/// @brief Реализация `radiation.h`.
#include "radiation.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

#include "fartools.h"
#include "i18n/tmci18n.h"

namespace {

/// Расхождение потока через контур и дальнего поля, при котором контур стоит неверно.
constexpr double kDisagree = 0.05;

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

Radiated radiatedPower(const QString &matrixFile, const TaskFile &task)
{
    Radiated out;
    const tpl::OutputSettings &o = task.project.output;
    const QFileInfo s(matrixFile);
    if (task.path.isEmpty() || !o.directionalPattern)
        return out;
    // Хвост имени (вариант, вход) у всех файлов расчёта один.
    const QString base = s.completeBaseName();
    const QString tail = base.startsWith(o.sMatrixFile, Qt::CaseInsensitive) ? base.mid(o.sMatrixFile.size()) : QString();
    const QString pattern = o.patternFile + tail;
    const QRegularExpression own(QLatin1Char('^') + QRegularExpression::escape(pattern) + QStringLiteral("(_f[0-9p]+)?(_\\d+(\\.\\d+)?MHz)?\\.DAT$"),
                                 QRegularExpression::CaseInsensitiveOption);
    const QStringList files = s.dir().entryList({pattern + QStringLiteral("*.DAT")}, QDir::Files).filter(own);
    if (files.isEmpty())
        return out;

    // Частоты по шагам: у каждой свои файлы «_f7.DAT» и «_f7.t». Иначе файл сигналов общий.
    tmcfar::Values t, up;
    const auto readSignal = [&](const QString &step) {
        t.clear();
        up.clear();
        const QByteArray signal = readAll(s.dir().filePath(o.signalFile + tail + step + QStringLiteral(".t")));
        const tmcsens::Ports ports = tmcsens::readPorts(signal.constData(), size_t(signal.size()));
        const int source = ports.source();
        if (source < 0)
            return;
        // Шаги задания идут в файле подряд, ДН остаётся от последнего.
        size_t start = 0;
        for (size_t i = 1; i < ports.t.size(); ++i)
            if (ports.t[i] < ports.t[i - 1])
                start = i;
        t.assign(ports.t.begin() + long(start), ports.t.end());
        up.assign(ports.port[size_t(source)].up.begin() + long(start), ports.port[size_t(source)].up.end());
    };

    QString loaded;
    bool any = false, missing = false;
    std::vector<std::pair<double, double>> found;
    double worst = 0;
    // Все частоты расчёта: по ним ядро решает, округлять ли окно накопления.
    tmcfar::Values tones;
    for (const QString &name : files) {
        const QByteArray text = readAll(s.dir().filePath(name));
        const tmcfar::Array a = tmcfar::readArray(text.constData(), size_t(text.size()));
        if (a.valid && own.match(name).captured(1).isEmpty())   // шаги задания — отдельные расчёты
            tones.push_back(a.freq);
    }
    std::sort(tones.begin(), tones.end());
    for (const QString &name : files) {
        const QString step = own.match(name).captured(1);
        if (!any || step != loaded)
            readSignal(step);
        any = true;
        loaded = step;
        if (t.empty()) {
            missing = true;
            continue;
        }
        const QByteArray text = readAll(s.dir().filePath(name));
        const tmcfar::Array a = tmcfar::readArray(text.constData(), size_t(text.size()));
        if (!a.valid)
            continue;
        const double from = o.patternTMin * 1e-9, to = tmcfar::windowEnd(from, o.patternTMax * 1e-9, a.freq, tones);
        const double in = std::norm(tmcfar::tone(t, up, a.freq, from, to)) / 2;
        const double power = tmcfar::contourPower(a);
        if (!(in > 0) || !std::isfinite(power))
            continue;
        found.emplace_back(a.freq * 1e-9, power / in);
        // Дальнее поле считается дольше: хватает первого, среднего и последнего файла.
        const qsizetype k = files.indexOf(name);
        if (k == 0 || k == files.size() / 2 || k == files.size() - 1)
            worst = std::max(worst, std::fabs(tmcfar::farPower(a, 180) / power - 1));
    }
    std::sort(found.begin(), found.end());
    for (const auto &[f, v] : found) {
        out.freq.push_back(f);
        out.part.push_back(v);
    }
    if (missing)
        out.problem = tmci18n::tr("Есть файлы ДН, но нет файла сигналов .t того же расчёта: падающая мощность неизвестна.",
                                  "There are pattern files but no .t signal file of the same calculation: the incident power is unknown.");
    else if (worst > kDisagree)
        out.problem = tmci18n::tr("Излучённой мощности верить нельзя: поток через контур ДН и дальнее поле расходятся на %1 %. Контур идёт в 8 шагах "
                                  "от края сетки — поглотитель и источники не должны его касаться.",
                                  "The radiated power is not reliable: the flux through the pattern contour and the far field differ by %1 %. The contour "
                                  "runs 8 cells from the edge of the grid; absorbers and sources must not touch it.")
                          .arg(100 * worst, 0, 'g', 3);
    return out;
}
