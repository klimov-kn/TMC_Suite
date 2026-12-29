/// @file main.cpp
/// @brief Точка входа TPL Designer: оболочка окна, меню, стек страниц и смена языка на лету.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса. Создаёт приложение,
/// подключает общее оформление пакета (`theme`, `dtheme`), язык (`tmci18n`, `tpl::setEnglish`),
/// сторож колеса мыши, короткое меню «Настройки (язык) · Справка (О программе)» и стек
/// из трёх страниц: стартовое окно, мастер задания, библиотека образцов. При смене языка
/// страницы пересоздаются, задание в работе переносится в новый мастер.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-windows
#include "filemaker.h"
#include "mainwindow.h"
#include "samplespage.h"
#include "settings.h"
#include "startwindow.h"
#include "dtheme.h"
#include "lang.h"
#include "wheelguard.h"
#include "kernelrun.h"

// Общее с программами пакета (gui_common): шрифты, окно «О программе», язык.
#include "aboutbox.h"
#include "i18n/tmci18n.h"
#include "theme.h"

#include "filedrop.h"
#include "recenttasks.h"
#include "skin/tmcskin.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QIcon>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>

#include <functional>

namespace {

/// @brief Окно программы: перед закрытием спрашивает о несохранённом задании.
class Shell : public QMainWindow
{
public:
    /// Можно ли закрываться; спрашивает человека, если есть что терять.
    std::function<bool()> mayClose;

protected:
    /// @brief Закрытие окна (крестик, Alt+F4, завершение работы Windows).
    /// @param[in,out] e  событие; отклоняется, если человек выбрал «Отмена»
    void closeEvent(QCloseEvent *e) override
    {
        if (mayClose && !mayClose())
            e->ignore();
        else
            QMainWindow::closeEvent(e);
    }
};

} // namespace

/// @brief Запускает TPL Designer: настраивает приложение, строит окно и входит в цикл событий.
///
/// Порядок: имя и организация приложения (для `QSettings`), хранилище настроек
/// (`settings::installStorage`), шрифты пакета, язык, таблица стилей `dtheme::styleSheet`,
/// `WheelGuard::install`, значок окна; затем оболочка `QMainWindow` со стеком страниц и
/// связи между страницами (создать, открыть, образцы, вспомогательные файлы, назад).
/// Первый аргумент командной строки, не начинающийся с `-`, открывается как задание.
/// @param[in] argc  число аргументов командной строки.
/// @param[in] argv  аргументы; `argv[1]` — необязательный путь к файлу `.tpl`.
/// @return Код завершения цикла событий Qt (`QApplication::exec`), 0 — штатный выход.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-windows
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("TPL Designer"));
    // Организация и имя нужны QSettings: без них настройки лягут под именем
    // исполняемого файла и потеряются при переименовании.
    app.setOrganizationName(QStringLiteral("TMC"));
    // Windows: настройки — в INI рядом с программами пакета, не в реестре (Т-27).
    settings::installStorage();
    // Linux (Wayland и панели задач GNOME/KDE) связывает окно с ярлыком в меню
    // приложений по этому имени. Без него окно остаётся безымянным квадратом даже
    // при установленном .desktop. На Windows и macOS вызов ничего не делает.
    app.setDesktopFileName(QStringLiteral("tpl-designer"));
    // Шрифты Inter и JetBrains Mono — те же, что вложены в программы пакета: таблица
    // стилей просит Inter, и без загрузки на машине без этого шрифта шёл Segoe UI.
    theme::setProgram(QStringLiteral("tpldesigner"));
    theme::uiFontFamily();
    // Язык интерфейса — общий выбор пакета (Настройки → Language / Язык).
    tmci18n::install();
    tpl::setEnglish(!tmci18n::russian());   // тексты генератора и окон дизайнера
    tmcskin::install([] { qApp->setStyleSheet(dtheme::styleSheet()); });
    // Колесо мыши листает страницу, а не значения полей, пока поле не выбрано щелчком.
    WheelGuard::install();

    // Значок ОКНА и панели задач. Значок самого .exe в проводнике берётся из ресурса
    // Windows (src/gui/app.rc) — это разные вещи, и нужны обе.
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/resources/app.ico")));

    // Запущен из ядра H или X (File -> New task): ядро передало свой канал и вид. Разбираем
    // до создания страниц — от этого зависят ядро нового задания и подсказка кнопки
    // «Рассчитать в ядре» (21.12.2026).
    const QStringList fileArgs = kernelrun::takeCallerOptions(app.arguments().mid(1));

    // Стартовый экран и мастер живут в одном окне: «В начало» возвращает сюда же,
    // не теряя набранного задания.
    //
    // Окно с коротким меню, как у программ пакета: «Настройки» (язык) и «Справка»
    // («О программе»). Меню «Файл» нет намеренно: создание, открытие и запись задания
    // ведут стартовый экран и мастер (решение 27.10.2026).
    Shell shell;
    shell.setWindowTitle(QStringLiteral("TPL Designer"));
    auto *rootWidget = new QStackedWidget;
    shell.setCentralWidget(rootWidget);
    QStackedWidget &root = *rootWidget;

    // Названия меню переводит словарь пакета («&Настройки» <-> «&Config»), пункт
    // «О программе» — свой текст на двух языках.
    QMenu *config = shell.menuBar()->addMenu(QStringLiteral("&Настройки"));
    QMenu *languageMenu = tmci18n::addLanguageMenu(config);
    QMenu *themeMenu = tmcskin::addThemeMenu(config);
    QMenu *help = shell.menuBar()->addMenu(QStringLiteral("&Справка"));
    QAction *about = help->addAction(QStringLiteral("&О программе TPL Designer..."), &shell, [&shell] {
        tmcabout::show(&shell, QStringLiteral("About TPL Designer"), QStringLiteral("TPL Designer"),
                       QString());
    });
    tmci18n::setOwnText(about, "&О программе TPL Designer...", "&About TPL Designer...");

    // Страницы окна. Тексты страниц берутся на действующем языке при создании, поэтому
    // при смене языка страницы создаются заново (см. ниже), а задание в работе
    // переносится в новый мастер. Обработчики берут страницы через pg — всегда текущие.
    /// @brief Текущие страницы стека; меняются целиком при смене языка.
    struct Pages {
        /// Стартовое окно (создать, открыть, образцы, вспомогательные файлы).
        StartWindow *start = nullptr;
        /// Мастер задания — главное рабочее окно; владеет проектом в работе.
        MainWindow *wizard = nullptr;
        /// Библиотека образцов.
        SamplesPage *library = nullptr;
    } pg;

    // Открыть файл задания вместо того, что сейчас в мастере (кнопка, список недавних, перетаскивание).
    const auto openTask = [&root, &pg](const QString &path) {
        if (pg.wizard->askToSave(root.window()) && pg.wizard->loadFromFile(path))
            root.setCurrentWidget(pg.wizard);
    };
    shell.mayClose = [&pg, &shell] { return pg.wizard->askToSave(&shell); };
    // Стартовый экран показан — список недавних и «Сейчас в работе» свежие.
    QObject::connect(rootWidget, &QStackedWidget::currentChanged, &shell, [&root, &pg] {
        if (!pg.start || root.currentWidget() != pg.start)
            return;
        pg.start->refreshRecent();
        const bool unsaved = pg.wizard->hasUnsavedChanges();
        pg.start->setCurrentTask(unsaved || pg.wizard->hasContent() ? pg.wizard->taskTitle() : QString(), unsaved);
    });
    filedrop::Options drop;
    drop.suffixes = {QStringLiteral("tpl")};
    drop.open = [openTask](const QStringList &files) { openTask(files.first()); };
    drop.hint = [](const QStringList &) { return tpl::tr("Отпустите — задание откроется", "Drop to open the task"); };
    filedrop::install(&shell, drop);

    // Создаёт три страницы на действующем языке, кладёт их в стек и связывает сигналы.
    auto build = [&root, &pg, openTask] {
        pg.start = new StartWindow;
        pg.wizard = new MainWindow;
        pg.library = new SamplesPage;
        root.addWidget(pg.start);
        root.addWidget(pg.wizard);
        root.addWidget(pg.library);

        // Перед тем как заменить задание в мастере другим, спрашиваем о несохранённом.
        // Ответ «Отмена» оставляет всё как было.
        //
        // «Создать» — это ВСЕГДА чистый лист. Мастер живёт в общем стеке и переживает
        // возврат на стартовый экран, поэтому без явного сброса кнопка открывала
        // предыдущее задание со всей его геометрией — как будто новое создать нельзя.
        // К прежнему заданию возвращает кнопка «Продолжить» на стартовом экране.
        QObject::connect(pg.start, &StartWindow::createRequested, &root, [&root, &pg] {
            if (!pg.wizard->askToSave(pg.start))
                return;
            pg.wizard->resetProject();
            root.setCurrentWidget(pg.wizard);
        });
        QObject::connect(pg.start, &StartWindow::continueRequested, &root,
                         [&root, &pg] { root.setCurrentWidget(pg.wizard); });

        // Открытие ведёт в тот же мастер, что и создание: править прочитанный файл
        // пользователь должен ровно теми же вкладками, а не отдельным «режимом чтения».
        // Не открылось — остаёмся на старте, о причине скажет само окно мастера.
        QObject::connect(pg.start, &StartWindow::openRequested, &root, [&pg, openTask] {
            const QString path = QFileDialog::getOpenFileName(
                pg.start, tpl::tr("Открыть задание", "Open task"),
                QFileInfo(recenttasks::files().value(0)).absolutePath(),
                tpl::tr("Задания TMC (*.tpl *.TPL);;Все файлы (*)",
                        "TMC tasks (*.tpl *.TPL);;All files (*)"));
            if (!path.isEmpty())
                openTask(path);
        });
        QObject::connect(pg.start, &StartWindow::recentRequested, &root, [&pg, openTask](const QString &path) {
            if (QFileInfo::exists(path)) {
                openTask(path);
                return;
            }
            QMessageBox::information(pg.start, tpl::tr("Файл не найден", "File not found"),
                                     tpl::tr("Файла больше нет:\n\n%1\n\nЗапись убрана из списка.",
                                             "The file is no longer there:\n\n%1\n\nThe entry is removed from the list.")
                                         .arg(QDir::toNativeSeparators(path)));
            recenttasks::remove(path);
            pg.start->refreshRecent();
        });
        QObject::connect(pg.wizard, &MainWindow::backToStartRequested, &root,
                         [&root, &pg] { root.setCurrentWidget(pg.start); });

        // Библиотека образцов. Открыть образец — значит начать с ним новое задание, поэтому
        // здесь тот же вопрос, что у «Создать»: работу в мастере молча не стираем.
        QObject::connect(pg.start, &StartWindow::samplesRequested, &root,
                         [&root, &pg] { root.setCurrentWidget(pg.library); });
        QObject::connect(pg.start, &StartWindow::searchRequested, &root, [&root, &pg](const QString &text) {
            root.setCurrentWidget(pg.library);
            pg.library->search(text);
        });

        // Мастерская вспомогательных файлов — окно, а не страница: её открывают по дороге,
        // не бросая того, над чем работают.
        QObject::connect(pg.start, &StartWindow::filesRequested, pg.start, [&pg] {
            FileMakerDialog dlg(pg.wizard->project(), pg.start);
            dlg.exec();
        });
        QObject::connect(pg.library, &SamplesPage::backRequested, &root,
                         [&root, &pg] { root.setCurrentWidget(pg.start); });
        QObject::connect(pg.library, &SamplesPage::openRequested, &root,
                         [&root, &pg](const tpl::Project &p,
                                      const QMap<QString, QByteArray> &companions) {
            if (!pg.wizard->askToSave(pg.library))
                return;
            pg.wizard->openSample(p, companions);
            root.setCurrentWidget(pg.wizard);
        });
    };
    build();

    // Смена языка: страницы пересоздаются на новом языке, задание в работе и открытая
    // страница сохраняются. Проверка — после обработчика меню языка (он меняет выбор),
    // поэтому отложена до возврата в цикл событий.
    const auto renew = [&root, &pg, &build] {
        const int page = root.currentIndex();
        const MainWindow::WorkState work = pg.wizard->workState();
        const QList<QWidget *> old = {pg.start, pg.wizard, pg.library};
        for (QWidget *w : old) {
            root.removeWidget(w);
            w->deleteLater();
        }
        build();
        pg.wizard->setWorkState(work);
        root.setCurrentIndex(page);
        emit root.currentChanged(page);
    };
    const auto retitle = [themeMenu] { tmcskin::retranslate(themeMenu); };
    QObject::connect(languageMenu, &QMenu::triggered, &shell, [&root, renew, retitle] {
        QTimer::singleShot(0, &root, [renew, retitle] {
            const bool english = !tmci18n::russian();
            if (english == tpl::english())
                return;
            tpl::setEnglish(english);
            retitle();
            renew();
        });
    });
    // Значки, картинки образцов и чертёж нарисованы в цветах темы — страницы строятся заново.
    // Тему может сменить и сама Windows, когда поверх страницы открыт диалог: он — потомок страницы, ждём его закрытия.
    QTimer repaint;
    repaint.setInterval(200);
    QObject::connect(&repaint, &QTimer::timeout, &root, [&repaint, renew] {
        if (QApplication::activeModalWidget() || QApplication::activePopupWidget())
            return;
        repaint.stop();
        renew();
    });
    QObject::connect(tmcskin::notifier(), &tmcskin::Notifier::changed, &repaint, qOverload<>(&QTimer::start));

    // ⚠️ Размер окна берём НЕ ровно 1280x820, а «не меньше, чем просит разметка».
    //
    // 1280 подбирались под Segoe UI. Системный шрифт Linux заметно шире, и при том же
    // числе панель инструментов теряла последнюю кнопку — окно открывалось уже своего
    // содержимого. Спросив разметку, получаем верный размер на любом шрифте, а на
    // Windows остаются те же 1280x820: там разметке этого хватает.
    shell.resize(shell.minimumSizeHint().expandedTo(QSize(1280, 820 + shell.menuBar()->sizeHint().height())));
    // Экран меньше (ноутбук с масштабом 125–150 %) — на весь экран: иначе низ окна, а с ним кнопки и плитки
    // библиотеки, оказывается за краем. 40 — заголовок окна.
    const QSize room = shell.screen()->availableSize();
    const bool cramped = shell.width() > room.width() || shell.height() + 40 > room.height();
    if (cramped)
        shell.resize(shell.size().boundedTo(room - QSize(0, 40)));

    // Задание можно назвать в командной строке: `TplDesigner задание.tpl`.
    //
    // Это не удобство, а обязательство: ярлык для меню приложений Linux объявлен как
    // `Exec=TplDesigner %f`, то есть система вправе передать нам файл — двойным щелчком
    // по .tpl или через «Открыть с помощью». Не разбирай мы аргумент, программа
    // молча открывалась бы пустой, а человек считал бы, что файл не читается.
    //
    // Не открылось — остаёмся на стартовом экране: причину уже назвало окно мастера,
    // и захлопывать программу из-за плохого аргумента незачем.
    //
    // Ключи `--kernel-link` и `--kernel` уже разобраны в начале (kernelrun::takeCallerOptions).
    if (!fileArgs.isEmpty() && !fileArgs.first().startsWith(QLatin1Char('-'))) {
        if (pg.wizard->loadFromFile(fileArgs.first()))
            root.setCurrentWidget(pg.wizard);
    }

    if (cramped)
        shell.showMaximized();
    else
        shell.show();
    return app.exec();
}
