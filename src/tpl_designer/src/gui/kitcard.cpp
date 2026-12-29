/// @file kitcard.cpp
/// @brief Реализация карточки комплекта заданий `KitCard`.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-samples
#include "kitcard.h"

#include "issuedialog.h"
#include "kernelnames.h"
#include "lang.h"
#include "tplreader.h"
#include "skin/tmcskin.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using namespace tpl::samples;

namespace {

/// @brief Создаёт надпись для HTML-текста с переносом строк и выделением мышью.
QLabel *rich()
{
    auto *l = new QLabel;
    l->setWordWrap(true);
    l->setTextFormat(Qt::RichText);
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    return l;
}

/// @brief Оборачивает виджет в рамку с заголовком.
QGroupBox *boxed(const QString &title, QWidget *w)
{
    auto *g = new QGroupBox(title);
    auto *l = new QVBoxLayout(g);
    l->setContentsMargins(10, 8, 10, 10);
    l->addWidget(w);
    return g;
}

/// @brief Папка программ пакета: на macOS — та, где лежат пакеты `.app`.
QString programsDir()
{
    QDir d(QCoreApplication::applicationDirPath());
#if defined(Q_OS_MACOS)
    if (d.dirName() == QLatin1String("MacOS"))
        d.cd(QStringLiteral("../../.."));
#endif
    return d.absolutePath();
}

/// @brief Имя файла задания из строки `tasks.txt`: «H;tasks/папка/имя.tpl;…» -> путь.
QString taskPath(const QString &line)
{
    return line.section(QLatin1Char(';'), 1, 1);
}

} // namespace

KitCard::KitCard(QWidget *parent)
    : QWidget(parent)
{
    auto *cl = new QVBoxLayout(this);
    cl->setContentsMargins(4, 0, 10, 10);
    cl->setSpacing(8);
    m_title = new QLabel;
    m_title->setObjectName(QStringLiteral("kitTitle"));
    m_title->setProperty("h2", true);
    m_title->setWordWrap(true);
    cl->addWidget(m_title);
    m_meta = new QLabel;
    m_meta->setProperty("mute", true);
    m_meta->setWordWrap(true);
    cl->addWidget(m_meta);
    for (QLabel *&p : m_pic) {
        p = new QLabel;
        p->setAlignment(Qt::AlignCenter);
        p->setMinimumWidth(100);
        p->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }
    cl->addWidget(m_pic[0]);
    m_summary = new QLabel;
    m_summary->setProperty("dim", true);
    m_summary->setWordWrap(true);
    cl->addWidget(m_summary);

    auto *save = new QPushButton(tpl::tr("Сохранить комплект…", "Save kit…"));
    save->setObjectName(QStringLiteral("kitSave"));
    save->setProperty("accent", true);
    save->setMinimumHeight(36);
    save->setToolTip(tpl::tr("Записать в папку все задания и пакетный файл, который их считает",
                             "Write all the tasks and the script that computes them to a folder"));
    connect(save, &QPushButton::clicked, this, &KitCard::onSave);
    cl->addWidget(save);
    m_how = rich();
    m_how->setObjectName(QStringLiteral("kitHow"));
    cl->addWidget(m_how);

    m_rows = rich();
    m_rows->setObjectName(QStringLiteral("kitRows"));
    cl->addWidget(boxed(tpl::tr("Результаты", "Results"), m_rows));
    m_plotBox = boxed(tpl::tr("График", "Plot"), m_pic[1]);
    cl->addWidget(m_plotBox);
    m_groups = rich();
    m_groups->setObjectName(QStringLiteral("kitGroups"));
    cl->addWidget(boxed(tpl::tr("Состав комплекта", "What is in the kit"), m_groups));
    m_view = rich();
    cl->addWidget(boxed(tpl::tr("Где смотреть результаты", "Where to look at the results"), m_view));

    auto *one = new QWidget;
    auto *ol = new QVBoxLayout(one);
    ol->setContentsMargins(0, 0, 0, 0);
    auto *row = new QHBoxLayout;
    m_group = new QComboBox;
    m_group->setObjectName(QStringLiteral("kitGroup"));
    m_task = new QComboBox;
    m_task->setObjectName(QStringLiteral("kitTask"));
    for (QComboBox *c : {m_group, m_task}) {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(12);
        c->setMaxVisibleItems(20);
        row->addWidget(c, 1);
    }
    ol->addLayout(row);
    auto *open = new QPushButton(tpl::tr("Открыть в редакторе", "Open in editor"));
    open->setObjectName(QStringLiteral("kitOpen"));
    connect(open, &QPushButton::clicked, this, &KitCard::onOpen);
    ol->addWidget(open);
    cl->addWidget(boxed(tpl::tr("Одно задание", "A single task"), one));
    cl->addStretch();
    connect(m_group, &QComboBox::currentIndexChanged, this, &KitCard::fillTasks);
}

void KitCard::setKit(const Kit &k)
{
    m_kit = k;
    m_title->setText(k.title);
    int sec = 0;
    bool timed = true;
    for (const KitGroup &g : k.groups) {
        sec += g.seconds;
        timed &= g.seconds > 0;
    }
    QStringList kern;
    if (k.kernels.contains(QLatin1Char('H')))
        kern << kernelProgram(tpl::Kernel::H);
    if (k.kernels.contains(QLatin1Char('X')))
        kern << kernelProgram(tpl::Kernel::X);
    m_meta->setText(tpl::tr("Комплект из ролика  ·  заданий: %1  ·  %2", "Kit from a video  ·  tasks: %1  ·  %2")
                        .arg(k.tasks.size()).arg(kern.join(QStringLiteral(", "))));
    m_summary->setText(k.summary);
    m_how->setText(tpl::tr("Чтобы получить эти результаты, нужно посчитать весь набор. Сохраните его в папку "
                           "и выполните в ней команду <b>%1</b>: все задания посчитаются по очереди.",
                           "To obtain these results the whole set has to be computed. Save it to a folder and run "
                           "<b>%1</b> there: the tasks are computed one after another.")
                       .arg(kitRunCommand())
                   + (timed ? tpl::tr(" Время на видеокарте RTX 5070 Ti — %1.", " Time on an RTX 5070 Ti graphics card: %1.").arg(kitTime(sec)) : QString()));

    const bool anyVideo = std::any_of(k.rows.cbegin(), k.rows.cend(), [](const KitResult &r) { return !r.video.isEmpty(); });
    const QString dim = tmcskin::css(QStringLiteral("<td style='color:#9fb0c8; padding-right:10px;' valign='top'>%1</td>"));
    const QString val = QStringLiteral("<td valign='top' style='padding-right:10px;'>%1</td>");
    QString h = QStringLiteral("<table cellspacing='0' cellpadding='3' width='100%'>");
    if (anyVideo)
        h += QStringLiteral("<tr>") + dim.arg(QString()) + dim.arg(tpl::tr("в ролике", "in the video")) + dim.arg(tpl::tr("расчёт", "computed")) + QStringLiteral("</tr>");
    for (const KitResult &r : k.rows) {
        h += QStringLiteral("<tr>") + dim.arg(r.label.toHtmlEscaped());
        if (anyVideo)
            h += val.arg(r.video.isEmpty() ? QStringLiteral("—") : r.video.toHtmlEscaped());
        h += val.arg(r.kernel.toHtmlEscaped()) + QStringLiteral("</tr>");
    }
    m_rows->setText(h + QStringLiteral("</table>"));

    h = QStringLiteral("<table cellspacing='0' cellpadding='3' width='100%'>");
    for (const KitGroup &g : k.groups) {
        h += QStringLiteral("<tr>") + val.arg(g.dir.toHtmlEscaped()) + dim.arg(g.text.toHtmlEscaped())
             + val.arg(tpl::tr("%1 шт.", "%1 pcs").arg(g.count)) + dim.arg(g.seconds > 0 ? kitTime(g.seconds) : QString())
             + QStringLiteral("</tr>");
    }
    m_groups->setText(h + QStringLiteral("</table>"));
    m_view->setText(k.view.toHtmlEscaped()
                    + (k.note.isEmpty() ? QString() : QStringLiteral("<p style='margin:8px 0 0 0;'>%1</p>").arg(k.note.toHtmlEscaped())));

    for (int i = 0; i < 2; ++i) {
        m_pix[i] = QPixmap();
        m_pix[i].loadFromData(kitPicture(k, i), "PNG");
    }
    m_plotBox->setVisible(!m_pix[1].isNull());
    fitPictures();

    m_group->blockSignals(true);
    m_group->clear();
    for (const KitGroup &g : k.groups)
        m_group->addItem(g.dir);
    m_group->blockSignals(false);
    fillTasks();
}

void KitCard::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    fitPictures();
}

void KitCard::fitPictures()
{
    const qreal dpr = devicePixelRatioF();
    const int room[2] = {width() - 14, width() - 40};
    for (int i = 0; i < 2; ++i) {
        if (m_pix[i].isNull()) {
            m_pic[i]->clear();
            m_pic[i]->setFixedHeight(0);
            continue;
        }
        // Больше исходного размера не растягиваем: картинка стала бы мыльной.
        const QSizeF s = QSizeF(m_pix[i].size()).scaled(QSizeF(std::clamp(room[i], 100, m_pix[i].width()), i == 0 ? 240 : 330), Qt::KeepAspectRatio);
        QPixmap p = m_pix[i].scaled((s * dpr).toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        p.setDevicePixelRatio(dpr);
        m_pic[i]->setPixmap(p);
        m_pic[i]->setFixedHeight(int(s.height()) + 2);
    }
}

void KitCard::fillTasks()
{
    m_task->clear();
    const QString head = QStringLiteral("tasks/%1/").arg(m_group->currentText());
    for (const QString &t : std::as_const(m_kit.tasks)) {
        const QString p = taskPath(t);
        if (p.startsWith(head))
            m_task->addItem(p.mid(head.size()), p);
    }
}

void KitCard::onSave()
{
    QSettings st;
    const QString last = st.value(QStringLiteral("samples/lastDir")).toString();
    const QString parent = QFileDialog::getExistingDirectory(
        this, tpl::tr("Где создать папку комплекта %1", "Where to create the kit folder %1").arg(m_kit.folder), last);
    if (parent.isEmpty())
        return;
    st.setValue(QStringLiteral("samples/lastDir"), parent);
    const QString dir = QDir(parent).filePath(m_kit.folder);
    // Ядра открывают файлы в системной кодировке Windows; путь вне её они отвергают (код 1).
    if (QString::fromLocal8Bit(dir.toLocal8Bit()) != dir) {
        QMessageBox::warning(this, tpl::tr("Эта папка не подходит", "This folder cannot be used"),
                             tpl::tr("В пути есть буквы, которых нет в системной кодировке Windows, и ядра не откроют "
                                     "задания:\n%1\n\nВыберите папку, в пути к которой только латинские буквы.",
                                     "The path contains letters missing from the Windows code page, so the kernels cannot "
                                     "open the tasks:\n%1\n\nChoose a folder with Latin letters only in its path.")
                                 .arg(QDir::toNativeSeparators(dir)));
        return;
    }
    if (QFile::exists(dir)
        && QMessageBox::warning(this, tpl::tr("Папка уже есть", "The folder already exists"),
                                tpl::tr("Папка уже существует:\n%1\n\nЗадания комплекта в ней будут записаны заново, посчитанные файлы останутся.",
                                        "The folder already exists:\n%1\n\nThe kit tasks in it will be written again, computed files will stay.")
                                    .arg(QDir::toNativeSeparators(dir)),
                                QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel)
               != QMessageBox::Save)
        return;

    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QString err = writeKit(m_kit, dir, programsDir());
    QApplication::restoreOverrideCursor();
    if (!err.isEmpty()) {
        QMessageBox::critical(this, tpl::tr("Не удалось записать комплект", "Failed to write the kit"), err);
        return;
    }
    const QString cmd = kitRunCommand(dir);
    QMessageBox box(QMessageBox::Information, tpl::tr("Комплект записан", "Kit written"),
                    tpl::tr("Папка комплекта:\n%1\n\nЗаданий: %2. Чтобы посчитать все, выполните команду:\n%3\n\n"
                            "Прерванный расчёт продолжится с места остановки. Описание — в файле README.txt.",
                            "Kit folder:\n%1\n\nTasks: %2. To compute them all, run the command:\n%3\n\n"
                            "An interrupted run continues from where it stopped. The description is in README.txt.")
                        .arg(QDir::toNativeSeparators(dir)).arg(m_kit.tasks.size()).arg(cmd),
                    QMessageBox::Ok, this);
    box.setTextInteractionFlags(Qt::TextSelectableByMouse);
    QPushButton *folder = box.addButton(tpl::tr("Открыть папку", "Open folder"), QMessageBox::ActionRole);
    QPushButton *copy = box.addButton(tpl::tr("Копировать команду", "Copy command"), QMessageBox::ActionRole);
    box.setDefaultButton(QMessageBox::Ok);
    box.exec();
    if (box.clickedButton() == folder)
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    else if (box.clickedButton() == copy)
        QApplication::clipboard()->setText(cmd);
}

void KitCard::onOpen()
{
    const QString path = m_task->currentData().toString();
    if (path.isEmpty())
        return;
    QTemporaryDir tmp;
    const QString err = tmp.isValid() ? writeKit(m_kit, tmp.path(), QString(), m_group->currentText()) : tmp.errorString();
    if (!err.isEmpty()) {
        QMessageBox::critical(this, tpl::tr("Не удалось открыть задание", "Failed to open the task"), err);
        return;
    }
    const QFileInfo fi(QDir(tmp.path()).filePath(path));
    const tpl::ReadResult r = tpl::readTplFile(fi.filePath());
    if (!r.ok()) {
        IssueDialog::report(this, tpl::tr("Не удалось прочитать файл", "Could not read the file"),
                            tpl::tr("Файл %1 прочитать не получилось.", "File %1 could not be read.").arg(fi.fileName()), r.errors, {});
        return;
    }
    if (!r.warnings.isEmpty()) {
        IssueDialog::report(this, tpl::tr("Задание прочитано с замечаниями", "The task was read with remarks"),
                            tpl::tr("Файл %1:", "File %1:").arg(fi.fileName()), {}, r.warnings);
    }
    QMap<QString, QByteArray> companions;
    for (const QFileInfo &q : fi.dir().entryInfoList({QStringLiteral("*.sig"), QStringLiteral("*.eps")}, QDir::Files)) {
        QFile f(q.filePath());
        if (f.open(QIODevice::ReadOnly))
            companions.insert(q.fileName(), f.readAll());
    }
    emit openRequested(r.project, companions);
}
