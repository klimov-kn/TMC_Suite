/// @file mainwindow.cpp
/// @brief Главное окно Qt оболочек ядер: меню и панель, обмен строкой состояния с расчётным потоком, полоса хода, закрытие.
///
/// Часть модуля «Оболочка счётного ядра». Связывает код ядра Windows-версии с Qt:
/// строка состояния (`TmcStatusHost`), окна сообщений (`TmcQtMessageBox`), закрытие
/// после пакетного расчёта (`TmcQtCloseFrame`); выполняет команды через карту
/// сообщений вида; показывает ход расчёта.
/// @see https://www.tamic.ru/docs/code/kernel-shell.html#main-window
#include "computedialog.h"     // Config -> Compute (GPU)
#include "tmccompute.h"
#include <QProgressBar>
#include <QStyle>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include "aboutbox.h"
#include "mainwindow.h"
#include "taskreport.h"
#include "filedrop.h"

#include <QApplication>
#include <algorithm>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QRegularExpression>
#include <QScrollBar>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QToolBar>

// Общий слой интерфейса объявляет MfcViewWidget::setView(CScrollView*). В этой
// программе CScrollView подменён прослойкой (см. planrt_prelude.h), поэтому
// заголовки общего слоя включаются при снятой подмене — иначе в объявлении
// оказался бы другой тип и программа не скомпоновалась бы.
#undef CScrollView
#include "commandupdate.h"
#include "mfcviewwidget.h"
#include "theme.h"
#include "i18n/tmci18n.h"
#include "mousewatchdog.h"
#include "printsupport.h"
#include "windowplacement.h"
#include "pathcheck.h"
#include "kernellink.h"
#include "recentfiles.h"
/// Подмена базового класса вида снова включена (см. `planrt_prelude.h`): её ждут заголовки ядра.
#define CScrollView TmcPlanRtScrollView

// Классы, перенесённые из Windows-версии: документ, вид и рамка окна.
#include "resource.h"
#include "MainFrm.h"
#include "PlanRT_HDoc.h"
#include "PlanRT_HView.h"
#include "Pl_iofor.h"
#include "planrt_app.h"

namespace {

// Единственное главное окно программы. Нужно обработчикам, которые зовёт код
// Windows-версии из расчётного потока: строка состояния, окно с вопросом,
// просьба закрыть программу.
/// Единственное главное окно; nullptr — ещё не создано или уже разрушено.
MainWindow *g_mainWindow = nullptr;

// --- Строка состояния для кода из MFC-версии -------------------------------------
// PL_GLFUN.CPP пишет ход счёта через CStatusBar::SetPaneText, а тот — через
// «хозяина» окна. Хозяин здесь такой: он переправляет текст главному окну.
// Вызов может прийти из расчётного потока, поэтому только через очередь
// событий Qt — трогать виджеты из чужого потока нельзя.
/// @brief Хозяин строки состояния рамки `CMainFrame`: пересылает текст панелей главному окну.
///
/// Остальные методы интерфейса `MfcQtHost` строке состояния не нужны и пусты.
/// @note Потоки: `hostSetStatusText` вызывается и из расчётного потока; текст
///       доставляется слоту `MainWindow::setStatusPane` через очередь событий.
/// @see https://www.tamic.ru/docs/code/kernel-shell.html#status-bar
class TmcStatusHost : public MfcQtHost
{
public:
    /// @brief Ставит в очередь главного потока показ текста в панели строки состояния.
    /// @param[in] pane номер панели (0, 1, 2).
    /// @param[in] text текст в локальной кодировке; NULL — пустая строка.
    void hostSetStatusText(int pane, const char *text) override
    {
        if (!g_mainWindow)
            return;
        QMetaObject::invokeMethod(g_mainWindow, "setStatusPane", Qt::QueuedConnection,
                                  Q_ARG(int, pane),
                                  Q_ARG(QString, text ? QString::fromLocal8Bit(text) : QString()));
    }

    // Строке состояния остальное не нужно.
    /// @name Пустые методы хозяина
    /// Перерисовка, размеры, захват мыши, таймеры, окна сообщений, прокрутка, разрешение
    /// экрана — строке состояния не нужны; возвращают безопасные значения (IDOK, 96 точек на дюйм).
    ///@{
    /// Пустая реализация метода `MfcQtHost` (строке состояния не нужен).
    void hostInvalidate(const RECT *, BOOL) override {}
    /// @brief Ничего не делает.
    void hostUpdateWindow() override {}
    /// @brief Отдаёт пустой прямоугольник.
    /// @param[out] r прямоугольник (все координаты 0); NULL — ничего.
    void hostGetClientRect(RECT *r) const override { if (r) { r->left = r->top = r->right = r->bottom = 0; } }
    /// @brief Ничего не делает.
    void hostSetCapture() override {}
    /// @brief Ничего не делает.
    void hostReleaseCapture() override {}
    /// @brief Таймер не ставится.
    /// @return 0 — таймера нет.
    UINT hostSetTimer(UINT, UINT) override { return 0; }
    /// @brief Таймера нет — снимать нечего.
    /// @return TRUE.
    BOOL hostKillTimer(UINT) override { return TRUE; }
    /// @brief Окно не показывается.
    /// @return `IDOK`.
    int  hostMessageBox(const char *, const char *, UINT) override { return IDOK; }
    /// @brief Ничего не делает.
    void hostSetScrollSizes(const SIZE &, const SIZE &, const SIZE &) override {}
    /// @brief Прокрутки нет.
    /// @return Точка (0, 0).
    CPoint hostScrollPosition() const override { return CPoint(0, 0); }
    /// @brief Ничего не делает.
    void hostScrollToPosition(const POINT &) override {}
    /// @brief Логическое разрешение по X.
    /// @return 96 точек на дюйм.
    int  hostLogicalDpiX() const override { return 96; }
    /// @brief Логическое разрешение по Y.
    /// @return 96 точек на дюйм.
    int  hostLogicalDpiY() const override { return 96; }
    ///@}
};

/// Хозяин строки состояния рамки (один на программу).
TmcStatusHost g_statusHost;

/// Окно сообщения для кода из MFC-версии (AfxMessageBox). Из расчётного потока
/// спрашивать пользователя нельзя, поэтому оттуда сообщение уходит в поток
/// вывода, а ответ берётся такой же, как у пакетного режима.
/// @param[in] text текст в локальной кодировке; NULL — пустой.
/// @param[in] type флаги `MB_*`; учитывается только `MB_YESNO`.
/// @return `IDYES`/`IDNO` для вопроса, иначе `IDOK`; из расчётного потока — `IDYES` или `IDOK`.
int TmcQtMessageBox(const char *text, UINT type)
{
    const QString message = text ? QString::fromLocal8Bit(text) : QString();
    if (QThread::currentThread() != QApplication::instance()->thread()) {
        qWarning("%s", qPrintable(message));
        return (type & MB_YESNO) ? IDYES : IDOK;
    }

    const QString caption = QString::fromLatin1(TmcPlanRtApp().windowTitle);
    if (type & MB_YESNO) {
        const QMessageBox::StandardButton answer =
            QMessageBox::question(g_mainWindow, caption, message,
                                  QMessageBox::Yes | QMessageBox::No);
        return (answer == QMessageBox::Yes) ? IDYES : IDNO;
    }
    QMessageBox::information(g_mainWindow, caption, message);
    return IDOK;
}

/// Однострочное сообщение библиотек (AfxMessageBox с одним доводом).
/// @param[in] text текст в локальной кодировке.
void TmcQtMessage(const char *text)
{
    TmcQtMessageBox(text, MB_OK);
}

/// Просьба расчётного ядра закрыть программу (пакетный режим).
///
/// Ставит в очередь главного потока вызов `MainWindow::closeFromKernel`; номер сообщения не используется.
void TmcQtCloseFrame(UINT)
{
    if (g_mainWindow)
        QMetaObject::invokeMethod(g_mainWindow, "closeFromKernel", Qt::QueuedConnection);
}

// --- Меню ---------------------------------------------------------------------
// Подписи и горячие клавиши дословно из ресурса IDR_PLANRTTYPE. Мнемоника «&»
// сохранена: пользователь, привыкший к Alt+F, должен попасть в то же меню.
/// @brief Пункт меню из таблицы ресурса.
struct MenuItem
{
    /// Номер команды; 0 — разделитель.
    UINT        id;          // 0 — разделитель
    /// Подпись с мнемоникой `&` (ASCII).
    const char *text;
    /// Сочетание клавиш в записи `QKeySequence`; nullptr — нет.
    const char *shortcut;
    /// true — пункт-переключатель с отметкой.
    bool        checkable;
};

/// @name Таблицы меню
/// Пункты меню File, Edit, View, Run, Config -> Viewer и хвоста меню Config — дословно
/// из ресурса IDR_PLANRTTYPE Windows-версии.
///@{
/// Таблица пунктов одного меню (см. описание группы).
const MenuItem kFileMenu[] = {
    { ID_FILE_NEW,           "&New task (TPL Designer)...", "Ctrl+N", false },
    { ID_FILE_OPEN,          "&Open...",        "Ctrl+O", false },
    { ID_FILE_CLOSE,         "&Close",          nullptr,  false },
    { ID_FILE_SAVE,          "&Save",           "Ctrl+S", false },
    { ID_FILE_SAVE_AS,       "Save &As...",     nullptr,  false },
    { 0, nullptr, nullptr, false },
    { ID_FILE_PRINT,         "&Print...",       "Ctrl+P", false },
    { ID_FILE_PRINT_PREVIEW, "Print Pre&view",  nullptr,  false },
    { ID_FILE_PRINT_SETUP,   "P&rint Setup...", nullptr,  false },
    { 0, nullptr, nullptr, false },
    { ID_APP_EXIT,           "E&xit",           nullptr,  false },
};

const MenuItem kEditMenu[] = {
    { ID_EDIT_EDIT,   "&Edit",   "Alt+F7", false },
    { 0, nullptr, nullptr, false },
    { ID_EDIT_UNDO,   "&Undo",   "Ctrl+Z", false },
    { 0, nullptr, nullptr, false },
    { ID_EDIT_CUT,    "Cu&t",    "Ctrl+X", false },
    { ID_EDIT_COPY,   "&Copy",   "Ctrl+C", false },
    { ID_EDIT_PASTE,  "&Paste",  "Ctrl+V", false },
};

const MenuItem kViewMenu[] = {
    { ID_VIEW_OUTPUT,               "Outp&ut",              "Alt+Shift+F4",  false },
    { ID_VIEW_FIELD_1,              "&Field and topology",  nullptr,         false },
    { ID_VIEW_STATISTICS,           "St&atistics",          "Shift+F4",      false },
    { ID_CONFIG_SMATRIX,            "S-&matrix",            "Ctrl+Shift+F4", false },
    { ID_VIEW_DIRECTIONALPATTERN,   "&Directional Pattern", "Ctrl+Alt+F4",   false },
};

const MenuItem kRunMenu[] = {
    { ID_RUN_RUN,          "Run",               "F5",       false },
    { ID_RUN_RESTARTALL,   "Load first step",   "Shift+F5", false },
    { 0, nullptr, nullptr, false },
    { ID_RUN_STARTSTEP,    "Run Step",          "F8",       false },
    { ID_RUN_RESTARTSTEP,  "Load Step",         "Shift+F8", false },
    { 0, nullptr, nullptr, false },
    { ID_RUN_SKIPSTEP,     "Skip Step",         "Ctrl+F6",  false },
    { ID_RUN_BACKSTEP,     "Back Step",         "Alt+F6",   false },
    { 0, nullptr, nullptr, false },
    { ID_RUN_STOP,         "&Stop",             "Alt+F5",   false },
};

const MenuItem kConfigViewerMenu[] = {
    { ID_CONFIG_VIEWER_OUTPUTSIGNAL,       "&Output signal",      nullptr, false },
    { ID_CONFIG_VIEWER_FIELD,              "&Field",              nullptr, false },
    { ID_CONFIG_VIEWER_SMATRIX,            "&S-matrix",           nullptr, false },
    { ID_CONFIG_VIEWER_DIRECTIONALPATTERN, "Directional Pattern", nullptr, false },
};

const MenuItem kConfigTailMenu[] = {
    { ID_VIEW_TOPOLOGY,           "T&opology",            "F4",      true  },
    { ID_VIEW_FIELD,              "&Field",               "Ctrl+F4", true  },
    { ID_CONFIG_SINCHRONIZATION,  "&Synchronization",     nullptr,   true  },
    { ID_CONFIG_DIRECTIONALPATTERN, "&Directional Pattern", nullptr, false },
};

// --- Панель инструментов ------------------------------------------------------
// Порядок кнопок и разделителей — из секции IDR_MAINFRAME TOOLBAR. Подсказки —
// вторая половина строк таблицы (после \n), как их показывала MFC.
///@}
/// @brief Кнопка панели инструментов из таблицы ресурса.
struct ToolItem
{
    /// Номер команды; 0 — разделитель.
    UINT        id;          // 0 — разделитель
    /// Имя значка в теме (`theme::commandIcon`) и основа имени кнопки `tb_<имя>`.
    const char *iconName;
    /// Подсказка и доступное имя кнопки.
    const char *tip;
};

/// Кнопки панели в порядке ресурса IDR_MAINFRAME TOOLBAR (первая — TPL Designer).
const ToolItem kToolBar[] = {
    { ID_FILE_NEW,                  "tpldesigner",                  "New task (TPL Designer)" },
    { ID_FILE_OPEN,                 "ID_FILE_OPEN",                 "Open" },
    { 0, nullptr, nullptr },
    { ID_EDIT_EDIT,                 "ID_EDIT_EDIT",                 "Extern edit" },
    { ID_VIEW_OUTPUT,               "ID_VIEW_OUTPUT",               "View output" },
    { ID_VIEW_FIELD_1,              "ID_VIEW_FIELD_1",              "View field and topology" },
    { ID_CONFIG_SMATRIX,            "ID_CONFIG_SMATRIX",            "View S-matrix" },
    { ID_VIEW_DIRECTIONALPATTERN,   "ID_VIEW_DIRECTIONALPATTERN",   "View Directional Pattern" },
    { 0, nullptr, nullptr },
    { ID_VIEW_STATISTICS,           "ID_VIEW_STATISTICS",           "View statistics dialog" },
    { 0, nullptr, nullptr },
    { ID_RUN_RESTARTALL,            "ID_RUN_RESTARTALL",            "Load first step" },
    { ID_RUN_RUN,                   "ID_RUN_RUN",                   "Run" },
    { ID_RUN_STOP,                  "ID_RUN_STOP",                  "Stop" },
    { ID_RUN_STARTSTEP,             "ID_RUN_STARTSTEP",             "Run step" },
    { ID_RUN_RESTARTSTEP,           "ID_RUN_RESTARTSTEP",           "Load step" },
    { ID_RUN_SKIPSTEP,              "ID_RUN_SKIPSTEP",              "Skip step" },
    { ID_RUN_BACKSTEP,              "ID_RUN_BACKSTEP",              "Back step" },
    { 0, nullptr, nullptr },
    { ID_VIEW_TOPOLOGY,             "ID_VIEW_TOPOLOGY",             "Output topology" },
    { ID_VIEW_FIELD,                "ID_VIEW_FIELD",                "Output fields" },
    { ID_CONFIG_SINCHRONIZATION,    "ID_CONFIG_SINCHRONIZATION",    "Synchronization" },
    { ID_CONFIG_DIRECTIONALPATTERN, "ID_CONFIG_DIRECTIONALPATTERN", "Export to directional Pattern file" },
    { 0, nullptr, nullptr },
    { ID_CONFIG_SOUND,              "ID_CONFIG_SOUND",              "Sound effect" },
    { ID_CONFIG_AUTORUN,            "ID_CONFIG_AUTORUN",            "Batch mode" },
    { 0, nullptr, nullptr },
    { ID_FILE_PRINT,                "ID_FILE_PRINT",                "Print" },
    { ID_APP_ABOUT,                 "ID_APP_ABOUT",                 "About" },
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    g_mainWindow = this;

    // Пиктограммы и разметка диалогов лежат в статической библиотеке. Без явной
    // ссылки компоновщик выбросил бы их инициализаторы: панель осталась бы без
    // картинок, а диалоги — без разметки.
    TmcPlanRtInstallResources();

    // Сообщения библиотек и вопросы кода Windows-версии — в окна Qt.
    tmc_set_message_handler(&TmcQtMessage);
    TmcPlanRtSetMessageBoxHandler(&TmcQtMessageBox);
    TmcPlanRtSetCloseHandler(&TmcQtCloseFrame);

    // Заголовок — строка IDR_MAINFRAME из ресурсов программы.
    setWindowTitle(QString::fromLatin1(TmcPlanRtApp().windowTitle));
    setWindowIcon(theme::appIcon());   // иконка программы (вариант A)

    m_mdi = new QMdiArea(this);
    m_mdi->setViewMode(QMdiArea::SubWindowView);
    m_mdi->setBackground(theme::bg());
    connect(tmcskin::notifier(), &tmcskin::Notifier::changed, this, [this] { m_mdi->setBackground(theme::bg()); });
    // Ядро в области документа ничего не рисует, только фон: высоту и ширину окна она не ограничивает,
    // его можно сжать до меню, кнопок и строки состояния.
    m_mdi->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    setCentralWidget(m_mdi);
    connect(m_mdi, &QMdiArea::subWindowActivated, this, &MainWindow::onSubWindowActivated);

    createMenus();
    createToolBar();
    createStatusBar();

    // Код, перенесённый из Windows-версии, достаёт строку состояния через
    // главное окно приложения (PutTrace, PutStatistics, PutSinchronizFlag).
    // Отдаём ему рамку, у которой строка состояния связана с нашей.
    m_frame = new CMainFrame();
    m_frame->m_wndStatusBar.SetHost(&g_statusHost);
    AfxGetApp()->m_pMainWnd = m_frame;
    // По этому указателю расчётный узел закрывает программу в пакетном режиме
    // (в Windows-версии его ставил CMainFrame::OnCreate).
    SetMainFramePointer__(m_frame);

    // В MFC доступность пунктов меню пересчитывалась в цикле ожидания
    // (ON_UPDATE_COMMAND_UI). Здесь то же самое делает таймер: состояние
    // меняется из расчётного потока, и меню должно за ним успевать.
    m_uiTimer = new QTimer(this);
    m_uiTimer->setInterval(200);
    connect(m_uiTimer, &QTimer::timeout, this, &MainWindow::updateCommandStates);
    m_uiTimer->start();

    resize(1130, 700);

    // Положение окна запоминается между запусками — как это делал
    // каркас MFC. Иначе окно каждый раз появляется в новом месте.
    tmcui::keepPlacement(this);

    // Защита от «залипшего» захвата мыши дочерним окном: без неё
    // программа может перестать отвечать после перетаскивания.
    tmcui::installMouseGrabWatchdog(this);
    updateCommandStates();

    // Задание открывается и перетаскиванием в окно.
    filedrop::Options drop;
    drop.suffixes = {QStringLiteral("tpl")};
    drop.open = [this](const QStringList &files) { openDocument(files.first()); };
    drop.hint = [](const QStringList &) { return tmci18n::tr("Отпустите — ядро откроет задание", "Drop to open the task in the kernel"); };
    filedrop::install(this, drop);
}

MainWindow::~MainWindow()
{
    // Разрушение окна закрывает окна документов, а на каждое закрытие область
    // MDI шлёт subWindowActivated. Слот читает карту действий, а её к тому
    // времени уже нет: члены разрушаются раньше базового QWidget. Поэтому
    // связь с областью документов снимаем первым делом.
    if (m_mdi)
        disconnect(m_mdi, nullptr, this, nullptr);

    for (TmcPlanRtWindow *d : m_documents) {
        // Виджет-хозяин Qt удалит позже, вместе с окном, а в своём деструкторе
        // он обращается к виду. Поэтому связь снимаем заранее — иначе выход из
        // программы кончается обращением к освобождённой памяти.
        if (d->widget)
            d->widget->setView(nullptr);
        delete d->view;
        delete d->doc;
        delete d;
    }
    SetMainFramePointer__(nullptr);
    AfxGetApp()->m_pMainWnd = nullptr;
    delete m_frame;
    g_mainWindow = nullptr;
}

QAction *MainWindow::makeAction(UINT id, const QString &text, const QString &shortcut,
                                bool checkable)
{
    QAction *a = new QAction(text, this);
    // Номер команды храним в самом действии: по нему работают
    // обновление состояния пунктов и автоматические проверки.
    a->setData(int(id));
    a->setObjectName(QStringLiteral("cmd_%1").arg(id));   // для проверок окон (Т-19)
    if (!shortcut.isEmpty())
        a->setShortcut(QKeySequence(shortcut));
    a->setCheckable(checkable);
    connect(a, &QAction::triggered, this, [this, id]() { dispatch(id); });
    m_actions.insert(id, a);
    return a;
}

void MainWindow::createMenus()
{
    const auto addItems = [this](QMenu *menu, const MenuItem *items, int count) {
        for (int i = 0; i < count; i++) {
            const MenuItem &it = items[i];
            if (!it.id) { menu->addSeparator(); continue; }
            menu->addAction(makeAction(it.id, QString::fromLatin1(it.text),
                                       it.shortcut ? QString::fromLatin1(it.shortcut) : QString(),
                                       it.checkable));
        }
    };

    QMenu *file = menuBar()->addMenu(QStringLiteral("&File"));
    addItems(file, kFileMenu, int(sizeof(kFileMenu) / sizeof(kFileMenu[0])));
    // Список недавних заданий — перед «Exit», как во вьюверах и в MFC (Т-17).
    m_recent = new TmcRecentFiles(this);
    {
        const QList<QAction *> items = file->actions();
        QAction *beforeExit = nullptr;
        for (int i = items.size() - 1; i >= 0; --i) {
            if (items.at(i)->isSeparator()) { beforeExit = items.at(i); break; }
        }
        m_recent->attachToMenu(file, beforeExit);
        m_recent->load();
        connect(m_recent, &TmcRecentFiles::fileRequested, this,
                [this](const QString &p) { openDocument(p); });
    }

    QMenu *edit = menuBar()->addMenu(QStringLiteral("&Edit"));
    addItems(edit, kEditMenu, int(sizeof(kEditMenu) / sizeof(kEditMenu[0])));
    // Пункт Edit → Edit (задание во внешнем редакторе) — не «Правка», как само меню.
    for (QAction *a : edit->actions())
        if (a->data().toUInt() == ID_EDIT_EDIT || a->text() == QLatin1String("&Edit"))
            tmci18n::setOwnText(a, "&Редактор задания", "&Edit");

    QMenu *view = menuBar()->addMenu(QStringLiteral("&View"));
    addItems(view, kViewMenu, int(sizeof(kViewMenu) / sizeof(kViewMenu[0])));
    view->addSeparator();
    // Показ панели и строки состояния делает сам Qt — обработчиков в виде нет.
    QAction *toolbarAction = new QAction(QStringLiteral("&Toolbar"), this);
    toolbarAction->setCheckable(true);
    toolbarAction->setChecked(true);
    connect(toolbarAction, &QAction::toggled, this, [this](bool on) {
        if (QToolBar *tb = findChild<QToolBar *>())
            tb->setVisible(on);
    });
    view->addAction(toolbarAction);
    QAction *statusAction = new QAction(QStringLiteral("&Status Bar"), this);
    statusAction->setCheckable(true);
    statusAction->setChecked(true);
    connect(statusAction, &QAction::toggled, this, [this](bool on) { statusBar()->setVisible(on); });
    view->addAction(statusAction);

    QMenu *run = menuBar()->addMenu(QStringLiteral("&Run"));
    addItems(run, kRunMenu, int(sizeof(kRunMenu) / sizeof(kRunMenu[0])));

    QMenu *config = menuBar()->addMenu(QStringLiteral("&Config"));
    {
        // Расчёт на видеокарте: проверка карты и драйвера, галочка (новое).
        QAction *compute = new QAction(QStringLiteral("Compute (&GPU)..."), this);
        compute->setIcon(QIcon(QStringLiteral(":/tmcicons/app/") + theme::program() + QStringLiteral("_sm.svg")));
        connect(compute, &QAction::triggered, this, &MainWindow::onComputeSettings);
        config->addAction(compute);
        tmci18n::addLanguageMenu(config);   // язык интерфейса (новое)
        tmcskin::addThemeMenu(config);
        config->addSeparator();
    }
    config->addAction(makeAction(ID_CONFIG_EDITOR, QStringLiteral("&Editor")));
    config->addSeparator();
    QMenu *viewer = config->addMenu(QStringLiteral("Viewer"));
    addItems(viewer, kConfigViewerMenu, int(sizeof(kConfigViewerMenu) / sizeof(kConfigViewerMenu[0])));
    QMenu *color = config->addMenu(QStringLiteral("&Color"));
    color->addAction(makeAction(ID_CONFIG_COLOR_BACKGROUND, QStringLiteral("&BackGround")));
    QMenu *format = config->addMenu(QStringLiteral("&Format"));
    format->addAction(makeAction(ID_CONFIG_FORMAT_OUTPUTDATAFILE, QStringLiteral("&OutputDataFile")));
    config->addSeparator();
    addItems(config, kConfigTailMenu, int(sizeof(kConfigTailMenu) / sizeof(kConfigTailMenu[0])));
    config->addSeparator();
    QMenu *sound = config->addMenu(QStringLiteral("Sound"));
    sound->addAction(makeAction(ID_CONFIG_SOUND, QStringLiteral("On/Off"), QString(), true));
    sound->addAction(makeAction(ID_CONFIG_SOUND_MELODY, QStringLiteral("Melody")));
    config->addAction(makeAction(ID_CONFIG_AUTORUN, QStringLiteral("&AutoRun"), QString(), true));
    config->addAction(makeAction(ID_CONFIG_SETUP, QStringLiteral("Setup")));

    QMenu *window = menuBar()->addMenu(QStringLiteral("&Window"));
    QAction *cascade = window->addAction(QStringLiteral("&Cascade"));
    connect(cascade, &QAction::triggered, m_mdi, &QMdiArea::cascadeSubWindows);
    QAction *tile = window->addAction(QStringLiteral("&Tile"));
    connect(tile, &QAction::triggered, m_mdi, &QMdiArea::tileSubWindows);
    QAction *arrange = window->addAction(QStringLiteral("&Arrange Icons"));
    connect(arrange, &QAction::triggered, m_mdi, &QMdiArea::tileSubWindows);

    QMenu *help = menuBar()->addMenu(QStringLiteral("&Help"));
    help->addAction(makeAction(ID_APP_ABOUT, QString::fromLatin1(TmcPlanRtApp().aboutMenuItem)));

    // Перед показом любого меню состояние пунктов пересчитывается — ровно так,
    // как каркас MFC опрашивал обработчики ON_UPDATE_COMMAND_UI перед выводом
    // меню на экран.
    const QList<QMenu *> menus = menuBar()->findChildren<QMenu *>();
    for (QMenu *menu : menus)
        connect(menu, &QMenu::aboutToShow, this, &MainWindow::updateCommandStates);
}

void MainWindow::createToolBar()
{
    QToolBar *tb = addToolBar(QStringLiteral("Toolbar"));
    tb->setMovable(false);
    tb->setIconSize(QSize(30, 30));    // новый набор: плитки 24 логических, крупнее для чтения

    for (const ToolItem &it : kToolBar) {
        if (!it.id) { tb->addSeparator(); continue; }
        QAction *a = m_actions.value(it.id, nullptr);
        if (!a)
            a = makeAction(it.id, QString::fromLatin1(it.tip));
        a->setIcon(theme::commandIcon(QString::fromLatin1(it.iconName)));
        a->setToolTip(QString::fromLatin1(it.tip));
        tb->addAction(a);
        // У кнопки — своё имя и подпись: по ним кнопки находят проверки окон
        // (UI Automation), а не по порядку (Т-19).
        if (QWidget *w = tb->widgetForAction(a)) {
            w->setObjectName(QStringLiteral("tb_") + QString::fromLatin1(it.iconName));
            w->setAccessibleName(QString::fromLatin1(it.tip));
        }
    }
}

void MainWindow::createStatusBar()
{
    // Три панели, как в CMainFrame::indicators Windows-версии:
    //   0 — ход счёта (PutTrace), 1 — статистика (PutStatistics),
    //   2 — что выводится (PutSinchronizFlag).
    m_statusTrace = new ProblemLabel(QStringLiteral("Ready"), this);
    m_statusTrace->setObjectName(QStringLiteral("tmcStatusTrace"));
    connect(m_statusTrace, &ProblemLabel::clicked, this, &MainWindow::showProblems);
    m_statusStat  = new QLabel(QString(), this);
    m_statusFlags = new QLabel(QString(), this);

    // Ход расчёта, как в Android-версии: этап и тонкая полоса с процентами.
    m_progressStage = new ProblemLabel(QString(), this);
    connect(m_progressStage, &ProblemLabel::clicked, this, &MainWindow::showProblems);
    m_progressStage->setObjectName(QStringLiteral("tmcProgressStage"));
    m_progress = new QProgressBar(this);
    m_progress->setObjectName(QStringLiteral("tmcProgress"));
    m_progress->setTextVisible(false);
    m_progress->setFixedWidth(220);
    m_progress->setFixedHeight(6);
    // Полоса стоит у ЛЕВОГО края строки состояния: правее идут панели с
    // числами (такт nT, что выводится, CPU/GPU), их ширина меняется, и полоса,
    // привязанная к ним справа, дёргалась. Подпись этапа — постоянной ширины,
    // чтобы и смена текста («Подготовка: препроцессор» -> «Шаг 2 из 3 ·
    // Расчёт 45%») не сдвигала остальное.
    m_progressStage->setFixedWidth(m_progressStage->fontMetrics().horizontalAdvance(
        QStringLiteral("Шаг 10 из 10 · Расчёт 100% · ждёт FieldView")) + 16);
    m_progressStage->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_progressStage->setVisible(false);
    m_progress->setVisible(false);
    statusBar()->addWidget(m_progress);
    statusBar()->addWidget(m_progressStage);
    statusBar()->addWidget(m_statusTrace, 1);

    statusBar()->addPermanentWidget(m_statusStat);
    statusBar()->addPermanentWidget(m_statusFlags);
    m_statusCompute = new QLabel(tmcComputeStatusText(), this);
    m_statusCompute->setObjectName(QStringLiteral("tmcComputeStatus"));
    statusBar()->addPermanentWidget(m_statusCompute);
    // В узком окне панели справа сжимаются (текст обрезается), а не налезают
    // друг на друга.
    for (QLabel *l : { m_statusStat, m_statusFlags, m_statusCompute })
        l->setMinimumWidth(40);
}

void MainWindow::setStatusPane(int pane, const QString &text)
{
    if (pane == 0 && text.startsWith(QLatin1String(kTaskErrorsMark))) {
        takeTaskErrors();
        return;
    }
    if (pane == 0)
        m_quiet.start();
    updateProgressFromStatus(pane, text);   // разбор — по исходному английскому тексту ядра
    const QString shown = tmci18n::translate(text);
    switch (pane) {
    case 0:
        m_statusTrace->setText(shown);
        m_statusTrace->setProblem(noteProblem(text));   // ошибка нажимается и открывает окно
        break;
    case 1:  m_statusStat->setText(shown);  break;
    default: m_statusFlags->setText(shown); break;
    }

}

errorhelp::Kind MainWindow::noteProblem(const QString &text)
{
    // Номер шага предупреждения ядро не пишет: он известен по «Start step n» … «Finish step n».
    static const QRegularExpression edge(QStringLiteral("^(Start|Finish) step (\\d+)"));
    const QRegularExpressionMatch em = edge.match(text);
    if (em.hasMatch())
        m_traceStep = em.captured(1) == QLatin1String("Start") ? em.captured(2).toInt() : 0;

    errorhelp::Message m = errorhelp::parse(text);
    m_shownProblem = -1;
    if (m.kind == errorhelp::Kind::None)
        return m.kind;
    if (m.step == 0)
        m.step = m_traceStep;
    if (m.text.startsWith(QLatin1String("Calculated ")) && m.text.contains(QLatin1String("skipped because"))) {
        m_skipped = text;               // итог: сами ошибки уже в списке
        if (!m_problems.isEmpty()) {
            m_shownProblem = 0;
            return m.kind;
        }
    }
    if (m_taskErrors && m.kind == errorhelp::Kind::Error && m.step > 0)
        for (int i = 0; i < m_problems.size(); ++i)
            if (m_problems[i].message.step == m.step) {     // следствие ошибки задания, которая уже в списке
                m_shownProblem = i;
                return m.kind;
            }
    for (int i = 0; i < m_problems.size(); ++i) {
        // Одну ошибку ядро пишет несколько раз: сразу, в итоге шага («Error at step n …: …») и в
        // итоге расчёта («Calculated with errors … First: …»). В списке она одна.
        const errorhelp::Message &old = m_problems[i].message;
        if ((m.step == 0 || m.step == old.step) && (m.text.endsWith(old.text) || old.text.endsWith(m.text))) {
            m_shownProblem = i;
            return m.kind;
        }
    }
    TmcPlanRtWindow *d = activeDocument();
    m_shownProblem = m_problems.size();
    m_problems << KernelProblem{ m, d ? QString::fromLocal8Bit(d->doc->GetPathName()) : QString() };
    return m.kind;
}

void MainWindow::takeTaskErrors()
{
    const QVector<errorhelp::Found> found = TmcTaskErrors();
    if (found.isEmpty())
        return;
    TmcPlanRtWindow *d = activeDocument();
    const QString task = d ? QString::fromLocal8Bit(d->doc->GetPathName()) : QString();
    m_problems.clear();
    for (const errorhelp::Found &f : found)
        m_problems << KernelProblem{ f.message, task, f.place, true };
    m_taskErrors = true;
    m_shownProblem = 0;
    m_quiet.start();
    m_statusTrace->setText(found.size() > 1
        ? tmci18n::tr("Ошибок в задании: %1. Щёлкните, чтобы увидеть список.", "Errors in the task: %1. Click to see the list.").arg(found.size())
        : tmci18n::translate(found.first().message.text));
    m_statusTrace->setProblem(errorhelp::Kind::Error);
}

void MainWindow::showProblems()
{
    if (m_problems.isEmpty())
        return;
    if (!m_errorDialog) {
        m_errorDialog = new ErrorDialog(this);
        m_errorDialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    int current = m_shownProblem;
    for (int i = 0; current < 0 && i < m_problems.size(); ++i)
        if (m_problems[i].message.kind == errorhelp::Kind::Error)
            current = i;
    m_errorDialog->setProblems(m_problems, qMax(0, current));
    m_errorDialog->show();
    m_errorDialog->raise();
    m_errorDialog->activateWindow();
}

void MainWindow::restoreProblem(TmcPlanRtWindow *d)
{
    if (m_shownProblem >= 0)
        return;
    if (!m_skipped.isEmpty()) {
        setStatusPane(0, m_skipped);
        return;
    }
    if (m_taskErrors) {
        takeTaskErrors();
        return;
    }
    const auto isError = [](const KernelProblem &p) { return p.message.kind == errorhelp::Kind::Error; };
    auto it = std::find_if(m_problems.cbegin(), m_problems.cend(), isError);
    if (it != m_problems.cend()) {
        const errorhelp::Message m = it->message;
        setStatusPane(0, m.step > 0 ? QStringLiteral("Step:%1;%2").arg(m.step).arg(m.text) : m.text);
    } else if (m_problems.isEmpty() && GetRunExitCode() == TMC_EXIT_TPL_ERROR) {
        // Ошибку задания, найденную до первого шага, ядро пишет только в консоль.
        const QString text = QString::fromLocal8Bit((LPCTSTR)d->doc->GetRectNode().GetErrorMessage());
        const QString status = QStringLiteral("Step:%1;%2").arg(d->doc->GetnStep()).arg(text);
        setStatusPane(0, errorhelp::parse(status).kind == errorhelp::Kind::None ? QStringLiteral("Error: no #STEP to calculate") : status);
    }
}

void MainWindow::closeFromKernel()
{
    close();
}

TmcPlanRtWindow *MainWindow::activeDocument() const
{
    // activeSubWindow() пуст, когда главное окно не на переднем плане, — тогда
    // гасли бы все команды задания и полоса хода (Т-14). currentSubWindow()
    // помнит последнее активное окно, как MDIGetActive() в MFC.
    QMdiSubWindow *sub = m_mdi->activeSubWindow();
    if (!sub)
        sub = m_mdi->currentSubWindow();
    if (!sub)
        return nullptr;
    for (TmcPlanRtWindow *d : m_documents) {
        if (d->sub == sub)
            return d;
    }
    return nullptr;
}

void MainWindow::dispatch(UINT commandId)
{
    // Печать. В карте вида она ведёт в CScrollView::OnFilePrint — в MFC это
    // делал каркас, а в слое совместимости там пусто, и кнопка «Печать» ничего
    // не делала. Печатаем тем же путём, что вьюверы: вид рисует себя на
    // принтер своим же OnDraw.
    if (commandId == ID_FILE_PRINT || commandId == ID_FILE_PRINT_PREVIEW
        || commandId == ID_FILE_PRINT_SETUP) {
        TmcPlanRtWindow *d = activeDocument();
        if (commandId == ID_FILE_PRINT_SETUP)
            tmcprint::pageSetup(this);
        else if (d && commandId == ID_FILE_PRINT)
            tmcprint::printView(this, d->view, QString::fromLocal8Bit(d->doc->GetTitle()));
        else if (d)
            tmcprint::previewView(this, d->view, QString::fromLocal8Bit(d->doc->GetTitle()));
        return;
    }

    if (commandId == ID_RUN_RUN || commandId == ID_RUN_STARTSTEP)
        prepareProgress(commandId);

    // Edit -> Edit (Alt+F7): открытое задание редактируется в TPL Designer — он
    // читает .tpl и сохраняет его же (L-5, как в Linux-версии). Внешний редактор
    // из Config -> Editor (обработчик вида OnEditEdit) остаётся запасным путём:
    // если TPL Designer не найден и человек не указал, где он лежит.
    if (commandId == ID_EDIT_EDIT) {
        if (TmcPlanRtWindow *d = activeDocument()) {
            const QString task = QString::fromLocal8Bit(d->doc->GetPathName());
            if (task.endsWith(QLatin1String(".tpl"), Qt::CaseInsensitive)
                && QFileInfo(task).isFile() && !tplDesignerPath(false).isEmpty()
                && launchTplDesigner(task))
                return;
        }
    }

    // Сначала — вид активного окна: там живут обработчики Windows-версии.
    if (TmcPlanRtWindow *d = activeDocument()) {
        MfcMessageMap map;
        d->view->TmcBuildMessageMap(map);
        if (map.call(commandId)) {
            d->widget->viewport()->update();
            updateCommandStates();
            return;
        }
    }

    // Затем — команды самого окна.
    switch (commandId) {
    case ID_FILE_NEW:   onNewDocument(); break;
    case ID_FILE_OPEN:  onOpenDocument(); break;
    case ID_FILE_CLOSE: onCloseDocument(); break;
    case ID_APP_EXIT:   close(); break;
    case ID_APP_ABOUT:  onAbout(); break;
    default:
        // Команда есть в меню, но обработчика нет — как в MFC, где пункт
        // оставался недоступным. Молчим, чтобы не пугать пользователя.
        break;
    }
}

void MainWindow::onNewDocument()
{
    // Новое задание создаётся в TPL Designer; готовый .tpl открывается здесь
    // (File -> Open) и считается.
    launchTplDesigner();
}

QString MainWindow::tplDesignerPath(bool askIfMissing)
{
    QSettings ini(qEnvironmentVariable("APPDATA") + QStringLiteral("/TMC_Suite_Qt/Paths.ini"),   // Unicode (Т-20)
                  QSettings::IniFormat);
    QStringList candidates;
    candidates << ini.value(QStringLiteral("TplDesigner")).toString();
    const QString dir = QCoreApplication::applicationDirPath();
    candidates << dir + QStringLiteral("/TplDesigner.exe")
               << dir + QStringLiteral("/TplDesigner/TplDesigner.exe")
               << dir + QStringLiteral("/../TplDesigner/TplDesigner.exe");
    // Путь, записанный установщиком (как у вьюверов).
    QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\TMC Suite"), QSettings::NativeFormat);
    candidates << reg.value(QStringLiteral("TplDesignerPath")).toString();
    const QString inst = reg.value(QStringLiteral("InstallPath")).toString();
    if (!inst.isEmpty())
        candidates << inst + QStringLiteral("/bin/TplDesigner.exe")
                   << inst + QStringLiteral("/TplDesigner/TplDesigner.exe");
    for (const QString &c : candidates) {
        if (!c.isEmpty() && QFileInfo(c).isFile())
            return QFileInfo(c).absoluteFilePath();
    }
    if (!askIfMissing)
        return QString();
    // Не нашли — спросить один раз и запомнить.
    const QString chosen = QFileDialog::getOpenFileName(
        this, tmci18n::tr("Где находится TPL Designer?", "Where is TPL Designer?"), dir,
        QStringLiteral("TPL Designer (TplDesigner.exe);;Programs (*.exe)"));
    if (chosen.isEmpty())
        return QString();
    ini.setValue(QStringLiteral("TplDesigner"), chosen);
    return chosen;
}

bool MainWindow::launchTplDesigner(const QString &task)
{
    const QString exe = tplDesignerPath(true);
    if (exe.isEmpty())
        return false;
    // TPL Designer читает задание из командной строки: `TplDesigner задание.tpl`.
    QStringList args = task.isEmpty() ? QStringList() : QStringList(task);
    // Канал обратно в это ядро: кнопка «Рассчитать в ядре» TPL Designer пришлёт по нему
    // сохранённое задание, и считать его будет это окно, а не новое ядро (21.12.2026).
    const QByteArray app(TmcPlanRtApp().appName);
    const char kernel = app.endsWith('X') ? 'X' : 'H';
    if (!m_link)
        m_link = new kernellink::Server(kernel, [this](const QString &p) { return runFromDesigner(p); }, this);
    const QString link = m_link->name();
    if (!link.isEmpty())
        args << QString::fromLatin1(kernellink::kLinkOption) << link
             << QString::fromLatin1(kernellink::kKernelOption) << QString(QChar::fromLatin1(kernel));
    const bool ok = QProcess::startDetached(exe, args, QFileInfo(exe).absolutePath());
    if (!ok)
        QMessageBox::warning(this, windowTitle(),
                             tmci18n::tr("Не удалось запустить TPL Designer:\n%1", "Cannot start TPL Designer:\n%1").arg(QDir::toNativeSeparators(exe)));
    updateViewerIndicators();
    return ok;
}

QString MainWindow::runFromDesigner(const QString &path)
{
    const QString abs = QFileInfo(path).absoluteFilePath();
    if (!QFileInfo(abs).isFile())
        return QStringLiteral("ERROR file not found: ") + QDir::toNativeSeparators(abs);
    if (!tmcui::pathFitsCodePage(abs))
        return QStringLiteral("ERROR the path contains characters outside the Windows code page");
    for (TmcPlanRtWindow *d : m_documents) {
        if (d->doc->IsRun())
            return QStringLiteral("BUSY");
    }
    // То же задание уже открыто: в окне прежний текст, а файл TPL Designer перезаписал.
    for (TmcPlanRtWindow *d : m_documents) {
        if (d->sub && d->sub->isVisible()
            && QFileInfo(QString::fromLocal8Bit(d->doc->GetPathName())) == QFileInfo(abs))
            d->sub->close();
    }
    const int before = int(m_documents.size());
    openDocument(abs);
    if (int(m_documents.size()) == before)
        return QStringLiteral("ERROR the kernel could not open the task");
    m_mdi->setActiveSubWindow(m_documents.last()->sub);
    // Расчёт — после возврата в цикл событий: окно задания уже показано и прочитано.
    QTimer::singleShot(0, this, [this] { runActiveDocument(); });
    if (isMinimized())
        showNormal();
    raise();
    activateWindow();
    return QStringLiteral("OK");
}

void MainWindow::runActiveDocument()
{
    if (activeDocument())
        dispatch(ID_RUN_RUN);
}

void MainWindow::runStepWithFields(int step)
{
    for (int k = 1; k < step && activeDocument(); ++k)
        dispatch(ID_RUN_SKIPSTEP);
    if (TmcPlanRtWindow *d = activeDocument()) {
        d->doc->SetOutFieldOutFlag(TRUE);
        d->doc->SetOutSinchrFieldOutFlag(TRUE);
        dispatch(ID_RUN_STARTSTEP);
    }
}

void MainWindow::onComputeSettings()
{
    ComputeDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted && m_statusCompute)
        m_statusCompute->setText(tmcComputeStatusText());
}

void MainWindow::updateViewerIndicators()
{
    // Кнопки запуска программ пакета: зелёный кружок — программа запущена.
    static const struct { UINT id; const char *icon; const char *exe; } kViewers[] = {
        { ID_FILE_NEW,                "tpldesigner",                "TplDesigner.exe" },
        { ID_VIEW_OUTPUT,             "ID_VIEW_OUTPUT",             "tmcros.exe" },
        { ID_VIEW_FIELD_1,            "ID_VIEW_FIELD_1",            "fieldview.exe" },
        { ID_CONFIG_SMATRIX,          "ID_CONFIG_SMATRIX",          "tmcgrout.exe" },
        { ID_VIEW_DIRECTIONALPATTERN, "ID_VIEW_DIRECTIONALPATTERN", "tmc_dn.exe" },
    };
    // Кнопка «Запуск» во время счёта: кружок горит, хотя сама кнопка недоступна.
    if (QAction *run = m_actions.value(ID_RUN_RUN, nullptr)) {
        TmcPlanRtWindow *d = activeDocument();
        const bool on = d && d->doc->IsRun();
        if (run->property("tmcIndicator").toBool() != on) {
            QIcon icon = theme::commandIconState(QStringLiteral("ID_RUN_RUN"), on);
            if (!icon.isNull()) {
                if (on) {       // значок из SVG в недоступной кнопке всегда серый, из готовых картинок — нет
                    QIcon lit;
                    for (int px : {24, 32, 48, 64})
                        for (QIcon::Mode m : {QIcon::Normal, QIcon::Disabled})
                            lit.addPixmap(icon.pixmap(px), m);
                    icon = lit;
                }
                run->setIcon(icon);
                run->setProperty("tmcIndicator", on);
            }
        }
    }
    for (const auto &v : kViewers) {
        QAction *a = m_actions.value(v.id, nullptr);
        if (!a || a->isCheckable())
            continue;
        const bool on = theme::programRunning(QString::fromLatin1(v.exe));
        const QString key = on ? QStringLiteral("on") : QStringLiteral("off");
        if (a->property("tmcIndicator").toString() == key)
            continue;
        const QIcon icon = theme::commandIconState(QString::fromLatin1(v.icon), on);
        if (!icon.isNull()) {
            a->setIcon(icon);
            a->setProperty("tmcIndicator", key);
        }
    }
}

void MainWindow::updateProgressFromStatus(int pane, const QString &text)
{
    // К какому шагу относятся такты. Номер шага в документе меняется раньше, чем приходит
    // «nTmax» нового шага, и последний такт прошлого шага засчитывался новому: полоса
    // прыгала в конец шага и стояла там, пока он не досчитается (дефект 192).
    TmcPlanRtWindow *doc = activeDocument();
    const int docStep = doc ? doc->doc->GetnStep() : 0;
    // Сообщения ядра (PL_GLFUN: PutTrace — панель 0, PutStatistics — панель 1):
    //   "Load prepr" / "UnLoad prepr." — препроцессор; "nTmax N" — начало счёта
    //   шага; "nT:k;..." — такт k; "Run Step s ..." — шаг s.
    if (pane == 1) {
        // Этап — по началу сообщений ядра: панель 1 — такты и построение блоков, панель 0 — препроцессор и чтение.
        if (text.startsWith(QLatin1String("nTmax "))) {
            m_progressTMax = text.mid(6).trimmed().toInt();
            m_progressT = 0;
            m_progressStep = docStep;
            m_progressPhase = PhaseGrid;
            followField();
        } else if (text.startsWith(QLatin1String("nT:"))) {
            const int t = text.mid(3).section(QLatin1Char(';'), 0, 0).section(QLatin1Char('('), 0, 0).toInt();
            if (m_progressStep == 0 || t < m_progressT)
                m_progressStep = docStep;   // такты пошли сначала — «nTmax» пропущен
            m_progressT = t;
            m_progressPhase = PhaseCalculation;
            m_waitsViewer = false;
        } else if (text.startsWith(QLatin1String("nX:")) || text.startsWith(QLatin1String("nNumNode"))) {
            m_progressPhase = PhaseBlocks;
        }
    } else if (pane == 0) {
        if (text.contains(QLatin1String("prepr"), Qt::CaseInsensitive))
            m_progressPhase = PhasePreprocessor;
        else if (text.startsWith(QLatin1String("Read"), Qt::CaseInsensitive))
            m_progressPhase = PhaseReading;
        else if (text.startsWith(QLatin1String("Waiting for FieldView")))
            m_waitsViewer = true;
    }
    refreshProgress();
}

void MainWindow::followField()
{
    TmcPlanRtWindow *d = activeDocument();
    CTmcRTH_IndanOutput *out = d ? d->doc->GetOutput() : nullptr;
    if (!out || !out->bOutField)
        return;
    const QString field = QFileInfo(QString::fromLocal8Bit((LPCSTR)out->csFileNameField)).absoluteFilePath();
    if (!m_shownField.isEmpty() && m_shownField != field)
        kernellink::showNextField(m_shownField, field);
    m_shownField = field;
}

void MainWindow::prepareProgress(UINT commandId)
{
    // Полоса хода заполняется ОДИН раз за весь расчёт, сколько бы шагов в нём
    // ни было. Для этого нужно число шагов. Ядро узнаёт его препроцессором в
    // начале счёта; спрашивать его во время счёта нельзя (препроцессор не
    // рассчитан на повторный вход), поэтому спрашиваем здесь — до запуска, в
    // главном потоке, как это делает «Пропустить шаг».
    TmcPlanRtWindow *d = activeDocument();
    if (!d || d->doc->IsRun())
        return;
    m_taskErrors = false;
    m_skipped.clear();
    m_problems.clear();             // список сообщений — свой у каждого расчёта
    m_shownProblem = -1;
    m_traceStep = 0;
    m_checkAfterRun = true;         // ошибка задания может закончить расчёт раньше первой проверки
    m_quiet.start();
    m_statusTrace->setProblem(errorhelp::Kind::None);
    const int first = qMax(1, d->doc->GetnStep());
    int last = first;
    if (commandId == ID_RUN_RUN) {
        const int n = d->doc->GetRectNode().GetNStepMax(d->doc->GetPathName());
        if (n >= first)
            last = n;
    }
    m_progressFirstStep = first;
    m_progressLastStep = last;
    m_progressPhase = PhaseNone;
    m_waitsViewer = false;
    m_progressT = 0;
    m_progressTMax = 0;
    m_progressStep = 0;
    m_progressDone = -1;
}

void MainWindow::refreshProgress()
{
    if (!m_progress)
        return;
    TmcPlanRtWindow *d = activeDocument();
    const bool running = d && d->doc->IsRun();
    if (running) {
        m_checkAfterRun = true;
        m_quiet.start();
    } else if (m_checkAfterRun && d && m_quiet.elapsed() >= 300) {  // служебные сообщения конца расчёта уже пришли
        m_checkAfterRun = false;    // до вызова: он снова приходит сюда через setStatusPane
        restoreProblem(d);
    }
    if (running || !m_progress->isVisible())
        m_progressStage->setProblem(errorhelp::Kind::None);
    if (!running) {
        if (m_progress->isVisible() && (m_progressDone >= 99 || !m_skipped.isEmpty())) {
            // Д-1: свип с ошибками досчитывается до конца (нули в .s, код 2) — метка
            // это показывает, иначе зелёное «Готово» скрывало бы ошибки.
            // Итог расчёта: код 2 — «с ошибками»; есть предупреждение W01 — «есть предупреждения».
            if (!m_skipped.isEmpty()) {
                m_progressStage->setText(tmci18n::tr("Готово, часть шагов пропущена", "Done, some steps skipped"));
                m_progressStage->setProperty("state", QStringLiteral("err"));
                m_progressStage->setProblem(errorhelp::Kind::Error);
            } else if (GetRunExitCode() == TMC_EXIT_CALC_ERROR) {
                m_progressStage->setText(tmci18n::tr("Готово с ошибками", "Done with errors"));
                m_progressStage->setProperty("state", QStringLiteral("err"));
                m_progressStage->setProblem(m_problems.isEmpty() ? errorhelp::Kind::None : errorhelp::Kind::Error);
            } else if (GetRunWarning()[0] != '\0') {
                // Предупреждение расчёта (незатухший отклик, ε + плазма в узле) — текст
                // ядро повторило в строке состояния в конце «Запуска».
                m_progressStage->setText(tmci18n::tr("Готово, есть предупреждения", "Done, with warnings"));
                m_progressStage->setProperty("state", QStringLiteral("warn"));
                m_progressStage->setProblem(m_problems.isEmpty() ? errorhelp::Kind::None : errorhelp::Kind::Warning);
            } else {
                m_progressStage->setText(tmci18n::tr("Готово", "Done"));
                m_progressStage->setProperty("state", QStringLiteral("ok"));
            }
            m_progress->setValue(100);
        } else {
            m_progress->setVisible(false);
            m_progressStage->setVisible(false);
        }
        m_progressStage->style()->unpolish(m_progressStage);
        m_progressStage->style()->polish(m_progressStage);
        return;
    }
    m_progressStage->setVisible(true);
    m_progressStage->setProperty("state", QStringLiteral("run"));
    m_progressStage->style()->unpolish(m_progressStage);
    m_progressStage->style()->polish(m_progressStage);

    // Номер шага — из документа. Число шагов запомнено до запуска (prepareProgress).
    const int nStep = d->doc->GetnStep();
    const int first = m_progressFirstStep;
    const int last = qMax(m_progressLastStep, nStep);
    const int steps = qMax(1, last - first + 1);
    const QString step = steps > 1
        ? tmci18n::tr("Шаг %1 из %2 · ", "Step %1 of %2 · ").arg(nStep).arg(last)
        : QString();

    if (m_progressPhase == PhaseCalculation && m_progressTMax > 0) {
        // Доля всего расчёта: готовые шаги плюс доля текущего.
        // Процент всего расчёта: (готовые шаги + nT/nTmax текущего) / число шагов.
        // Подготовка шага (препроцессор, блоки, сетка) процентов не добавляет.
        const double inStep = qBound(0.0, double(m_progressT) / m_progressTMax, 1.0);
        const double total = (qBound(0, m_progressStep - first, steps - 1) + inStep) / steps;
        const int pct = int(qBound(0.0, 100.0 * total, 100.0));
        m_progressDone = qMax(m_progressDone, pct);   // не откатывается назад
        m_progress->setVisible(true);
        m_progress->setRange(0, 100);
        m_progress->setValue(m_progressDone);
        m_progressStage->setText(step + tmci18n::tr("Расчёт %1%", "Calculation %1%").arg(m_progressDone)
                                 + (m_waitsViewer ? tmci18n::tr(" · ждёт FieldView", " · waits for FieldView") : QString()));
        return;
    }

    // Подготовка (препроцессор, построение блоков, сетка): процентов у этих
    // этапов нет, поэтому только подпись — без «бегущей» полосы. Уже набранная
    // доля (если это не первый шаг) остаётся на полосе неподвижно.
    QString what;
    switch (m_progressPhase) {
    case PhaseReading:      what = tmci18n::tr("задание", "the task"); break;
    case PhasePreprocessor: what = tmci18n::tr("препроцессор", "preprocessor"); break;
    case PhaseBlocks:       what = tmci18n::tr("блоки", "blocks"); break;
    case PhaseGrid:         what = tmci18n::tr("сетка", "grid"); break;
    default:                what = tmci18n::tr("запуск", "starting"); break;
    }
    // Полоса видна и неподвижна: пустая на первом шаге, с уже набранной
    // долей — на следующих.
    m_progress->setVisible(true);
    m_progress->setRange(0, 100);
    m_progress->setValue(qMax(0, m_progressDone));
    m_progressStage->setText(step + tmci18n::tr("Подготовка: %1", "Preparing: %1").arg(what));
}

void MainWindow::onOpenDocument()
{
    // Фильтр — из строки IDR_PLANRTTYPE: «Planar RT H analyzer Files (*.tpl)».
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open"), QString(),
        QString::fromLatin1(TmcPlanRtApp().docTypeName) + QStringLiteral(";;All Files (*.*)"));
    if (!path.isEmpty())
        openDocument(path);
}

void MainWindow::openDocument(const QString &pathArg)
{
    const QString path = QFileInfo(pathArg).absoluteFilePath();   // до смены текущей папки
    // Путь с буквами вне кодовой страницы Windows расчётный код открыл бы не
    // тот (café\ -> cafe\) — не открываем, а объясняем (Т-20).
    if (!tmcui::pathFitsCodePage(path)) {
        QMessageBox::warning(this, windowTitle(),
            tmci18n::tr("Путь к заданию не читается в этой версии Windows "
                        "(нужна Windows 10 версии 1903 или новее):\n%1",
                        "The task path cannot be read in this version of Windows "
                        "(Windows 10 version 1903 or newer is needed):\n%1").arg(QDir::toNativeSeparators(path)));
        return;
    }
    // Препроцессор пишет временный файл ($$vr$$s.prc) в текущую папку. В Windows-версии
    // ею становилась папка задания (её выставляло окно открытия файла); из ярлыка или
    // проводника текущей может оказаться Program Files без права записи.
    QDir::setCurrent(QFileInfo(path).absolutePath());

    m_taskErrors = false;
    m_skipped.clear();
    m_problems.clear();
    m_shownProblem = -1;
    TmcPlanRtWindow *d = new TmcPlanRtWindow;
    d->doc = CPlanRT_HDoc::TmcCreate();
    d->doc->SetPathName(path.toLocal8Bit().constData());
    d->doc->SetTitle(QFileInfo(path).fileName().toLocal8Bit().constData());

    d->view = CPlanRT_HView::TmcCreate();
    d->view->m_pDocument = d->doc;

    d->widget = new MfcViewWidget(this);
    d->widget->setView(d->view);
    // Прокручивать нечего: вид ядра — сплошной фон.
    d->widget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    d->widget->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(d->widget, &MfcViewWidget::statusTextChanged, this, &MainWindow::setStatusPane);

    d->sub = m_mdi->addSubWindow(d->widget);
    d->sub->setWindowIcon(theme::appIcon());   // иконка программы (вариант A)
    d->sub->setWindowTitle(QFileInfo(path).fileName());
    d->sub->setAttribute(Qt::WA_DeleteOnClose, false);
    // Ctrl+F4 в программе — Config -> Field (как в MFC). У окна MDI тот же
    // встроенный ярлык «закрыть»; два одинаковых ярлыка Qt гасит оба (Т-15).
    if (QMenu *sys = d->sub->systemMenu()) {
        for (QAction *a : sys->actions())
            if (a->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_F4))
                a->setShortcut(QKeySequence());
    }
    d->widget->show();
    // В Windows-версии дочернее окно создаётся развёрнутым (WS_MAXIMIZE в
    // CChildFrame::PreCreateWindow) — повторяем.
    d->sub->showMaximized();

    m_documents.append(d);
    if (m_recent)
        m_recent->add(path);   // список недавних заданий (Т-17)

    // Вид читает настройки и файл задания — тот же порядок, что в MFC:
    // OnInitialUpdate вызывается после того, как окно получило размер.
    // В пакетном режиме (/Ar, /Arb, Config -> AutoRun) вид запускает расчёт прямо отсюда,
    // мимо dispatch(): число шагов для полосы хода узнаём заранее, иначе после первого шага
    // она показывала бы 100 % и «Шаг N из N» (дефект 192).
    if (IsAutoRun())
        prepareProgress(ID_RUN_RUN);
    d->widget->initialUpdate();
    d->widget->horizontalScrollBar()->setRange(0, 0);   // иначе колесо мыши сдвигало бы невидимый лист
    d->widget->verticalScrollBar()->setRange(0, 0);

    updateCommandStates();
}

void MainWindow::onCloseDocument()
{
    if (QMdiSubWindow *sub = m_mdi->activeSubWindow())
        sub->close();
}

void MainWindow::onAbout()
{
    // Содержание окна — из диалога IDD_ABOUTBOX ресурса программы, плюс строка
    // о модели счёта, которую Windows-версия дописывала во время работы.
    const TmcPlanRtAppInfo &app = TmcPlanRtApp();
    tmcabout::show(this, QString::fromLatin1(app.aboutMenuItem).remove(QLatin1Char('&')),
                   QString::fromLatin1(app.aboutProduct),
                   QStringLiteral("%1<br>Model : %2")
                       .arg(QString::fromLatin1(app.aboutCopyright),
                            QString::fromLatin1((const char *)GetModel())));
}

void MainWindow::onSubWindowActivated(QMdiSubWindow *)
{
    updateCommandStates();
}

void MainWindow::updateCommandStates()
{
    TmcPlanRtWindow *d = activeDocument();
    const bool hasDoc = (d != nullptr);

    // Без открытого документа доступны только команды самого окна — тот же
    // смысл, что в Windows-версии, где при закрытых окнах показывалось короткое
    // меню IDR_MAINFRAME.
    for (QMap<UINT, QAction *>::iterator it = m_actions.begin(); it != m_actions.end(); ++it) {
        const UINT id = it.key();
        const bool always = (id == ID_FILE_NEW || id == ID_FILE_OPEN ||
                             id == ID_APP_EXIT || id == ID_APP_ABOUT);
        it.value()->setEnabled(always || hasDoc);
    }

    // Дальше слово за обработчиками ON_UPDATE_COMMAND_UI вида — тем же кодом,
    // что и на Windows: доступность пунктов Run и Stop, галочки Topology,
    // Field, Synchronization, Sound, AutoRun. Ничего из этого здесь не
    // повторяется, иначе условия пришлось бы держать в двух местах.
    if (hasDoc) {
        // Доступность и отметки — обработчиками ON_UPDATE_COMMAND_UI вида (тот же код, что в MFC).
        tmccmd::updateActions(m_actions, d->view);
        // Команда без обработчика ни в виде, ни в окне ничего не делает — пусть
        // будет недоступна, как в MFC (Save, Undo, Cut, Copy, Paste; Т-16).
        MfcMessageMap map;
        d->view->TmcBuildMessageMap(map);
        static const UINT kWindowCommands[] = {
            ID_FILE_NEW, ID_FILE_OPEN, ID_FILE_CLOSE, ID_APP_EXIT, ID_APP_ABOUT,
            ID_FILE_PRINT, ID_FILE_PRINT_PREVIEW, ID_FILE_PRINT_SETUP, ID_EDIT_EDIT };
        for (QMap<UINT, QAction *>::iterator it = m_actions.begin(); it != m_actions.end(); ++it) {
            bool handled = map.handlers().count(it.key()) != 0;
            for (UINT w : kWindowCommands)
                handled = handled || (w == it.key());
            if (!handled)
                it.value()->setEnabled(false);
        }
    }
    updateViewerIndicators();
    refreshProgress();
}

bool MainWindow::stopAllAndConfirm()
{
    // Тот же порядок, что в CMainFrame::OnClose Windows-версии: если счёт идёт
    // и это не пакетный режим — спросить; затем остановить и дождаться потока.
    for (TmcPlanRtWindow *d : m_documents) {
        if (d->doc->IsRun() && !IsBatchRun()) {
            const QMessageBox::StandardButton answer = QMessageBox::warning(
                this, windowTitle(),
                tmci18n::tr("Идёт расчёт. Остановить и закрыть?", "Computation in progress. Stop and close?"),
                QMessageBox::Yes | QMessageBox::No);
            if (answer != QMessageBox::Yes)
                return false;
        }
    }
    for (TmcPlanRtWindow *d : m_documents)
        d->doc->StopAndWait();
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!stopAllAndConfirm()) {
        event->ignore();
        return;
    }
    if (m_uiTimer)
        m_uiTimer->stop();
    event->accept();
}
