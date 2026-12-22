// Запись рисунков графиков — описание в chartexport.h.
/// @file chartexport.cpp
/// @brief Реализация `chartexport.h`.
#include "chartexport.h"

#include <QBuffer>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#include <QSvgGenerator>

#include <cmath>

#include "chartwidget.h"
#include "i18n/tmci18n.h"

namespace {

/// Точек устройства в точке экрана: целые координаты вида прежней программы не дают ступенек.
constexpr int kFine = 10;
/// Точек экрана на дюйм при записи: размер рисунка не зависит от монитора.
constexpr int kScreenDpi = 96;

std::function<QString()> &documentPath()
{
    static std::function<QString()> path;
    return path;
}

} // namespace

void setChartDocument(std::function<QString()> path)
{
    documentPath() = std::move(path);
}

/// @brief Рисует один раз в открытый файл или в память.
static bool drawVector(QIODevice *out, bool toPdf, const VectorPicture &picture, const QString &title)
{
    bool drawn = false;
    if (toPdf) {
        QPdfWriter pdf(out);
        pdf.setTitle(title);
        pdf.setCreator(QStringLiteral("TMC Suite"));
        pdf.setPageSize(QPageSize(picture.size * 72.0 / kScreenDpi, QPageSize::Point, QString(), QPageSize::ExactMatch));
        pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
        pdf.setResolution(kScreenDpi * kFine);
        QPainter p;
        if (p.begin(&pdf)) {
            picture.paint(p, &pdf, kFine);
            drawn = p.end();
        }
    } else {
        const QSize size(int(std::ceil(picture.size.width() * kFine)), int(std::ceil(picture.size.height() * kFine)));
        QSvgGenerator svg;
        svg.setOutputDevice(out);
        svg.setTitle(title);
        svg.setDescription(QStringLiteral("TMC Suite"));
        svg.setResolution(kScreenDpi * kFine);
        svg.setSize(size);
        svg.setViewBox(QRect(QPoint(0, 0), size));
        QPainter p;
        if (p.begin(&svg)) {
            picture.paint(p, &svg, kFine);
            drawn = p.end();
        }
    }
    return drawn;
}

bool writeVector(const QString &file, const VectorPicture &picture, const QString &title)
{
    if (!picture.paint || picture.size.isEmpty())
        return false;
    const bool pdf = QFileInfo(file).suffix().compare(QLatin1String("pdf"), Qt::CaseInsensitive) == 0;
    for (int i = 1; i < picture.passes; ++i) {
        QBuffer measured;
        measured.open(QIODevice::WriteOnly);
        drawVector(&measured, pdf, picture, title);
    }
    // Прежний файл заменяется только целиком записанным новым.
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly) && drawVector(&out, pdf, picture, title) && out.commit();
}

QString saveImageAs(QWidget *window, const QImage &image, const QString &path, const VectorPicture &vector)
{
    const QFileInfo document(path);
    QString filter = QStringLiteral("PNG (*.png);;JPEG (*.jpg);;BMP (*.bmp)");
    if (vector.paint)
        filter += tmci18n::tr(";;SVG, векторный (*.svg);;PDF, векторный (*.pdf)", ";;SVG, vector (*.svg);;PDF, vector (*.pdf)");
    QFileDialog dialog(window, tmci18n::tr("Сохранить рисунок", "Save image"), document.absolutePath(), filter);
    dialog.setObjectName(QStringLiteral("saveImage"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(QStringLiteral("png"));
    QObject::connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog](const QString &chosen) {
        const qsizetype dot = chosen.lastIndexOf(QLatin1String("*."));
        dialog.setDefaultSuffix(chosen.mid(dot + 2).chopped(1));
    });
    dialog.selectFile((document.completeBaseName().isEmpty() ? QStringLiteral("graph") : document.completeBaseName())
                      + QStringLiteral(".png"));
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return QString();
    const QString file = dialog.selectedFiles().constFirst(), suffix = QFileInfo(file).suffix().toLower();
    const bool lines = vector.paint && (suffix == QLatin1String("svg") || suffix == QLatin1String("pdf"));
    if (lines ? writeVector(file, vector, document.completeBaseName()) : image.save(file))
        return file;
    QMessageBox::warning(window, window->windowTitle(),
                         tmci18n::tr("Не удалось записать %1", "Cannot write %1").arg(QDir::toNativeSeparators(file)));
    return QString();
}

QString saveChart(ChartWidget *chart)
{
    // Имя окна в имени файла: рисунки разных окон одного документа не затирают друг друга.
    QString own = chart->window()->objectName();
    own.remove(QStringLiteral("Window"));
    const QFileInfo document(documentPath() ? documentPath()() : QString());
    QString name = document.completeBaseName();
    name += (name.isEmpty() || own.isEmpty() ? QString() : QStringLiteral("_")) + own;
    // Рисунок берётся до окна выбора файла: расчёт может идти дальше.
    const QImage image = chart->grab().toImage();
    return saveImageAs(chart->window(), image, QDir(document.absolutePath()).filePath(name + QStringLiteral(".png")), chart->vectorPicture());
}
