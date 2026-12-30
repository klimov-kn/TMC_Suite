/// @file mainwindow.cpp
/// @brief Главное окно TMC_DN: таблицы меню и панели, строка состояния для потока расчёта, открытие документов, передача команд виду, печать.
///
/// Часть модуля «Вьювер TMC_DN». Описание методов — в `mainwindow.h`.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#commands
#include "fullscreen.h"
#include "aboutbox.h"
#include "mainwindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QThread>
#include <QToolBar>

#include "dnviewwidget.h"
#include "filedrop.h"
#include "mfcviewwidget.h"
#include "welcomepanel.h"
#include "commandupdate.h"
#include "recentfiles.h"
#include "theme.h"
#include "printsupport.h"
#include "i18n/tmci18n.h"
#include "pathcheck.h"
#include <QDir>
#include "mousewatchdog.h"
#include "windowplacement.h"
#include "autofit.h"
#include "liverefresh.h"
#include "missingnote.h"
#include "viewpicture.h"
#include "viewportpanel.h"
#include "freqmapwindow.h"
#include "phasewindows.h"
#include "polarwindow.h"
#include "freqset.h"
#include "arcwindow.h"
#include "echowindow.h"
#include "farwindow.h"
#include "sensorwindow.h"

// Классы, перенесённые из Windows-версии: документ, вид и рамка окна.
// c2darray.h идёт первым: документ держит указатель на решётку излучателей,
// а в Windows-версии это объявление приходило из stdafx.h программы.
#include "c2DArray.h"
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "MainFrm.h"
#include "resource.h"
#include "docstamp.h"
#include "markerlink.h"

/// 1 — идёт расчёт ДН в отдельном потоке: данные документа читать нельзя (определён в `TMCGROUTView.cpp`).
extern volatile LONG g_lTmcDnCalcRunning;

// Разметка диалогов из dialogs/dialog_registry.cpp (порождён rc2ui):
// заполняет таблицы слоя совместимости — «диалог -> разметка» и
// «номер элемента -> имя».
/// @brief Регистрирует разметку диалогов TMC_DN в слое совместимости (определение — в `dialogs/dialog_registry.cpp`).
void TmcInstallDialogs_tmc_dn();

namespace {

// Подписи меню — дословно из ресурсов Windows-версии (IDR_TMCGROTYPE).
// Мнемоника «&» и подсказки клавиш сохранены: пользователь, привыкший к Alt+F,
// должен попасть в то же меню.
/// @brief Пункт меню: номер команды, подпись, сочетание клавиш.
struct MenuItem
{
    /// Номер команды из `resource.h`; 0 — разделитель.
    UINT        id;          // 0 — разделитель
    /// Подпись с мнемоникой `&`.
    const char *text;
    /// Сочетание клавиш; nullptr — нет.
    const char *shortcut;
};

/// Меню File.
const MenuItem kFileMenu[] = {
    { ID_FILE_NEW,           "&New",             "Ctrl+N" },
    { ID_FILE_OPEN,          "&Open...",         "Ctrl+O" },
    { ID_FILE_CLOSE,         "&Close",           nullptr },
    { ID_FILE_SAVE,          "&Save",            "Ctrl+S" },
    { ID_FILE_SAVE_AS,       "Save &As...",      nullptr },
    { 0, nullptr, nullptr },
    { ID_FILE_PRINT,         "&Print...",        "Ctrl+P" },
    { ID_FILE_PRINT_PREVIEW, "Print Pre&view",   nullptr },
    { ID_FILE_PRINT_SETUP,   "P&rint Setup...",  nullptr },
    { 0, nullptr, nullptr },
    { ID_APP_EXIT,           "E&xit",            nullptr },
};

// В TMC_DN пункта «To S-matrix» нет: диаграмма направленности строится по
// решётке излучателей, а не по S-матрице.
/// Меню Edit (без пункта To S-matrix).
const MenuItem kEditMenu[] = {
    { ID_EDIT_DOCUMENT,           "&Characteristics",      "Ctrl+D" },
    { ID_EDIT_ADDCHARACTERISTICS, "&Add characteristics",  "Ctrl+A" },
    { ID_EDIT_EDIT,               "&Editor",               "Alt+F7" },
};

/// Подменю View > Zoom.
const MenuItem kZoomMenu[] = {
    { ID_VIEW_RESIZECTRLR,   "&ReSize viewport", "Ctrl+R" },
    { 0, nullptr, nullptr },
    { ID_VIEW_ZOOM_ZOOMP,    "Zoom +",           "+" },
    { ID_VIEW_ZOOM_ZOOMXP,   "Zoom +X",          "X" },
    { ID_VIEW_ZOOM_ZOOMYP,   "Zoom +Y",          "Y" },
    { ID_VIEW_ZOOM_ZOOM,     "Zoom -",           "-" },
    { ID_VIEW_ZOOM_ZOOMX,    "Zoom -X",          "Shift+X" },
    { ID_VIEW_ZOOM_ZOOMY,    "Zoom -Y",          "Shift+Y" },
    { 0, nullptr, nullptr },
    { ID_VIEW_RESIZEWINDOW,  "R&esize window",   "Ctrl+T" },
    { ID_VIEW_AUTOXSIZE,     "Auto X size",      "Alt+X" },
    { ID_VIEW_AUTOYSIZE,     "Auto Y size",      "Alt+Y" },
};

/// Подменю View > Translate > Change Xmax, Xmin.
const MenuItem kChangeXMenu[] = {
    { ID_VIEW_CHANGEXMAXXMIN_DECRIMENT,        "Decrement", "Left" },
    { ID_VIEW_CHANGEXMAXXMIN_INCREMENT,        "Increment", "Right" },
    { ID_VIEW_TRANSLATE_CHANGEXMAXXMIN_HOME,   "Home",      "Home" },
    { ID_VIEW_TRANSLATE_CHANGEXMAXXMIN_END,    "End",       "End" },
};

/// Подменю View > Translate > Change Ymax, Ymin.
const MenuItem kChangeYMenu[] = {
    { ID_VIEW_CHANGEYMAXYMIN_DECREMENT, "Decrement", "V" },
    { ID_VIEW_CHANGEYMAXYMIN_INCREMENT, "Increment", "Up" },
};

/// Подменю Config > Color.
const MenuItem kColorMenu[] = {
    { ID_CONFIG_COLOR_BACKGROUND, "&Background", nullptr },
    { ID_CONFIG_COLOR_GRID,       "&Grid",       nullptr },
    { ID_CONFIG_COLOR_AXIS,       "&Axies",      nullptr },
    { ID_CONFIG_COLORPOINT,       "&Point",      nullptr },
    { ID_CONFIG_COLOR_GRAPHICS,   "&Graphics",   nullptr },
};

// Панель инструментов — порядок кнопок и разделителей из секции
// IDR_MAINFRAME TOOLBAR ресурсов TMC_DN.
/// @brief Кнопка панели: номер команды, имя пиктограммы, подсказка.
struct ToolItem
{
    /// Номер команды; 0 — разделитель.
    UINT        id;          // 0 — разделитель
    /// Имя пиктограммы в наборе темы (`theme::commandIcon`).
    const char *iconName;
    /// Подсказка.
    const char *tip;
};

/// Кнопки панели инструментов в порядке ресурса `IDR_MAINFRAME`.
const ToolItem kToolBar[] = {
    { ID_FILE_OPEN,                          "ID_FILE_OPEN",                          "Open" },
    { 0, nullptr, nullptr },
    { ID_EDIT_ADDCHARACTERISTICS,            "ID_EDIT_ADDCHARACTERISTICS",            "Add characteristics" },
    { ID_EDIT_DOCUMENT,                      "ID_EDIT_DOCUMENT",                      "Characteristics" },
    { 0, nullptr, nullptr },
    { ID_EDIT_GRAPHICSPARAMETERS,            "ID_EDIT_GRAPHICSPARAMETERS",            "Viewport" },
    { ID_VIEW_GRAPHICS,                      "ID_VIEW_GRAPHICS",                      "Redraw data" },
    { 0, nullptr, nullptr },
    { ID_VIEW_RESIZECTRLR,                   "ID_VIEW_RESIZECTRLR",                   "ReSize viewport" },
    { 0, nullptr, nullptr },
    { ID_VIEW_ZOOM_ZOOMP,                    "ID_VIEW_ZOOM_ZOOMP",                    "Zoom +" },
    { ID_VIEW_ZOOM_ZOOMXP,                   "ID_VIEW_ZOOM_ZOOMXP",                   "Zoom +X" },
    { ID_VIEW_ZOOM_ZOOMYP,                   "ID_VIEW_ZOOM_ZOOMYP",                   "Zoom +Y" },
    { ID_VIEW_ZOOM_ZOOM,                     "ID_VIEW_ZOOM_ZOOM",                     "Zoom -" },
    { ID_VIEW_ZOOM_ZOOMX,                    "ID_VIEW_ZOOM_ZOOMX",                    "Zoom -X" },
    { ID_VIEW_ZOOM_ZOOMY,                    "ID_VIEW_ZOOM_ZOOMY",                    "Zoom -Y" },
    { 0, nullptr, nullptr },
    { ID_VIEW_RESIZEWINDOW,                  "ID_VIEW_RESIZEWINDOW",                  "Resize window" },
    { ID_VIEW_AUTOXSIZE,                     "ID_VIEW_AUTOXSIZE",                     "Auto X size" },
    { ID_VIEW_AUTOYSIZE,                     "ID_VIEW_AUTOYSIZE",                     "Auto Y size" },
    { 0, nullptr, nullptr },
    { ID_VIEW_TRANSLATE_CHANGEXMAXXMIN_HOME, "ID_VIEW_TRANSLATE_CHANGEXMAXXMIN_HOME", "Home" },
    { ID_VIEW_TRANSLATE_CHANGEXMAXXMIN_END,  "ID_VIEW_TRANSLATE_CHANGEXMAXXMIN_END",  "End" },
    { ID_VIEW_CHANGEXMAXXMIN_DECRIMENT,      "ID_VIEW_CHANGEXMAXXMIN_DECRIMENT",      "Decrement X" },
    { ID_VIEW_CHANGEXMAXXMIN_INCREMENT,      "ID_VIEW_CHANGEXMAXXMIN_INCREMENT",      "Increment X" },
    { ID_VIEW_CHANGEYMAXYMIN_DECREMENT,      "ID_VIEW_CHANGEYMAXYMIN_DECREMENT",      "Decrement Y" },
    { ID_VIEW_CHANGEYMAXYMIN_INCREMENT,      "ID_VIEW_CHANGEYMAXYMIN_INCREMENT",      "Increment Y" },
    { 0, nullptr, nullptr },
    { ID_FILE_PRINT,                         "ID_FILE_PRINT",                         "Print" },
    { ID_APP_ABOUT,                          "ID_APP_ABOUT",                          "About TMC_DN" },
};

} // namespace

namespace {

// Строка состояния для кода, перенесённого из Windows-версии.
//
// Функции PutTrace и PutStatistics (tmcgroutview.cpp) пишут текст не через вид,
// а через строку состояния главной рамки: AfxGetApp()->m_pMainWnd->m_wndStatusBar.
// В Windows это была настоящая CStatusBar; здесь у неё должен быть «хозяин»,
// иначе текст (в TMC_DN это «Pattern; Freq=10 GHz» в правой части) никуда не
// попадёт. Хозяин обязан реализовать весь интерфейс MfcQtHost, но строке
// состояния из него нужен ровно один метод — остальные пустые.
/// @brief Хозяин строки состояния рамки `CMainFrame`: передаёт текст `PutTrace`/`PutStatistics` в строку состояния главного окна.
///
/// Из потока расчёта текст передаётся через очередь событий главного окна. Остальные
/// методы интерфейса `MfcQtHost` строке состояния не нужны и ничего не делают.
class StatusBarHost : public MfcQtHost
{
public:
    /// @brief Запоминает главное окно.
    /// @param[in] owner главное окно; не владеет
    explicit StatusBarHost(MainWindow *owner) : m_owner(owner) {}

    /// @brief Показывает текст ячейки `pane` в строке состояния главного окна (из чужого потока — через очередь событий).
    /// @param[in] pane номер ячейки: 0 — левая, 1 — правая
    /// @param[in] text текст в локальной кодировке
    void hostSetStatusText(int pane, const char *text) override
    {
        if (!m_owner)
            return;
        const QString s = tmcDrawnText(text);
        // PutStatistics зовётся и из потока расчёта диаграммы. Менять надпись
        // в чужом потоке нельзя, поэтому оттуда — через очередь событий окна.
        if (QThread::currentThread() == m_owner->thread()) {
            m_owner->putStatusText(pane, s);
        } else {
            MainWindow *owner = m_owner;
            QMetaObject::invokeMethod(owner, [owner, pane, s]() {
                owner->putStatusText(pane, s);
            }, Qt::QueuedConnection);
        }
    }

    // Ниже — то, чем строка состояния не пользуется.
    /// @brief Не нужно строке состояния; ничего не делает.
    void hostInvalidate(const RECT *, BOOL) override {}
    /// @brief Не нужно строке состояния; ничего не делает.
    void hostUpdateWindow() override {}
    /// @brief Не нужно строке состояния: возвращает пустой прямоугольник.
    /// @param[out] rect прямоугольник (обнуляется); NULL — ничего не делается
    void hostGetClientRect(RECT *rect) const override
    {
        if (rect) { rect->left = rect->top = rect->right = rect->bottom = 0; }
    }
    /// @brief Не нужно строке состояния; ничего не делает.
    void hostSetCapture() override {}
    /// @brief Не нужно строке состояния; ничего не делает.
    void hostReleaseCapture() override {}
    /// @brief Не нужно строке состояния: таймер не заводится.
    /// @param[in] id номер таймера
    /// @return `id`.
    UINT hostSetTimer(UINT id, UINT) override { return id; }
    /// @brief Не нужно строке состояния.
    /// @return TRUE.
    BOOL hostKillTimer(UINT) override { return TRUE; }
    /// @brief Не нужно строке состояния: окно не показывается.
    /// @return 0.
    int  hostMessageBox(const char *, const char *, UINT) override { return 0; }
    /// @brief Не нужно строке состояния; ничего не делает.
    void hostSetScrollSizes(const SIZE &, const SIZE &, const SIZE &) override {}
    /// @brief Не нужно строке состояния.
    /// @return (0, 0).
    CPoint hostScrollPosition() const override { return CPoint(0, 0); }
    /// @brief Не нужно строке состояния; ничего не делает.
    void hostScrollToPosition(const POINT &) override {}
    /// @brief Не нужно строке состояния.
    /// @return 96 точек на дюйм.
    int  hostLogicalDpiX() const override { return 96; }
    /// @brief Не нужно строке состояния.
    /// @return 96 точек на дюйм.
    int  hostLogicalDpiY() const override { return 96; }

private:
    /// Главное окно, куда уходит текст; не владеет.
    MainWindow *m_owner;
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    // Пиктограммы собраны в статическую библиотеку. Компоновщик выбрасывает
    // инициализатор ресурсов, если на него никто не ссылается, поэтому зовём
    // его явно — иначе панель окажется без картинок.
    Q_INIT_RESOURCE(tmc_dn);

    // Разметка диалогов (dialogs/dialog_registry.cpp, порождён rc2ui).
    // Вызов явный по той же причине, что и Q_INIT_RESOURCE: файл лежит в
    // статической библиотеке, и без ссылки на него компоновщик его не подключит —
    // диалоги остались бы без разметки.
    TmcInstallDialogs_tmc_dn();

    // Заголовок — как в ресурсах Windows-версии (строка IDR_MAINFRAME).
    // Строка AFX_IDS_APP_TITLE в том же .rc осталась от TMCGROUT и не берётся.
    setWindowTitle(QStringLiteral("Tamic Directional Pattern Viewer"));
    setWindowIcon(theme::appIcon());   // иконка программы (вариант A)

    m_mdi = new QMdiArea(this);
    m_mdi->setViewMode(QMdiArea::SubWindowView);
    m_mdi->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_mdi->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setCentralWidget(m_mdi);
    connect(m_mdi, &QMdiArea::subWindowActivated, this, &MainWindow::onSubWindowActivated);

    createMenus();
    createViewportPanel();

    // Перед показом каждого меню обновляем состояние его пунктов — тот же
    // порядок, что был в MFC: каркас опрашивал обработчики обновления,
    // а не хранил состояние отдельно.
    for (QMenu *menu : menuBar()->findChildren<QMenu *>())
        connect(menu, &QMenu::aboutToShow, this, [this]() { updateCommandStates(); });

    createToolBar();
    createStatusBar();

    // Код, перенесённый из Windows-версии, достаёт строку состояния через
    // главное окно приложения. Отдаём ему рамку, у которой строка состояния
    // связана с нашей — так PutTrace и PutStatistics работают без правок.
    m_frame = new CMainFrame();
    m_statusHost = new StatusBarHost(this);
    m_frame->m_wndStatusBar.SetHost(m_statusHost);
    AfxGetApp()->m_pMainWnd = m_frame;

    resize(1130, 700);

    // Положение окна запоминается между запусками — как это делал
    // каркас MFC. Иначе окно каждый раз появляется в новом месте.
    tmcui::keepPlacement(this);

    // Защита от «залипшего» захвата мыши дочерним окном: без неё
    // программа может перестать отвечать после перетаскивания.
    tmcui::installMouseGrabWatchdog(this);
    updateMenuForDocument();

    m_recent->showIn(new WelcomePanel(m_mdi, [this]() { onOpenDocument(); }));
    filedrop::Options drop;
    drop.suffixes = {QStringLiteral("dat"), QStringLiteral("dop"), QStringLiteral("$op"), QStringLiteral("t")};
    drop.many = true;
    drop.open = [this](const QStringList &files) {
        for (const QString &file : files)
            openDocument(file);
    };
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

    for (TmcDocumentWindow *d : m_documents) {
        // Сначала отвязываем вид от виджета. Виджеты Qt удаляются позже нас
        // (они дети окна), и в своём деструкторе виджет-хозяин трогает вид:
        // если вид уже удалён, это обращение к освобождённой памяти.
        if (d->widget)
            d->widget->setView(nullptr);
        delete d->view;
        delete d->doc;
        delete d;
    }
    delete m_frame;
    delete static_cast<StatusBarHost *>(m_statusHost);
}

QAction *MainWindow::makeAction(UINT id, const QString &text, const QString &shortcut)
{
    QAction *a = new QAction(text, this);
    // Номер команды храним в самом действии: по нему работают
    // обновление состояния пунктов и автоматические проверки.
    a->setData(int(id));
    if (!shortcut.isEmpty())
        a->setShortcut(QKeySequence(shortcut));
    connect(a, &QAction::triggered, this, [this, id]() { dispatch(id); });
    m_actions.insert(id, a);
    return a;
}

void MainWindow::createMenus()
{
    QMenu *file = menuBar()->addMenu(QStringLiteral("&File"));
    for (const MenuItem &it : kFileMenu) {
        if (!it.id) { file->addSeparator(); continue; }
        file->addAction(makeAction(it.id, QString::fromLatin1(it.text),
                                   it.shortcut ? QString::fromLatin1(it.shortcut) : QString()));
        if (it.id == ID_FILE_OPEN) {
            QAction *all = file->addAction(QStringLiteral("Open all frequencies..."));
            all->setObjectName(QStringLiteral("actionOpenAllFrequencies"));
            connect(all, &QAction::triggered, this, &MainWindow::onOpenAllFrequencies);
            QAction *echo = file->addAction(QStringLiteral("Open RCS..."));
            echo->setObjectName(QStringLiteral("actionOpenEcho"));
            connect(echo, &QAction::triggered, this, &MainWindow::onOpenEcho);
            QAction *distant = file->addAction(QStringLiteral("Far sensor..."));
            distant->setObjectName(QStringLiteral("actionOpenFar"));
            connect(distant, &QAction::triggered, this, &MainWindow::onOpenFar);
        }
    }

    // Недавние файлы — перед «Exit», как в TMCGROUT и TMCROS.
    m_recent = new TmcRecentFiles(this);
    const QList<QAction *> items = file->actions();
    const auto line = std::find_if(items.rbegin(), items.rend(), [](const QAction *a) { return a->isSeparator(); });
    m_recent->attachToMenu(file, line == items.rend() ? nullptr : *line);
    m_recent->load();
    connect(m_recent, &TmcRecentFiles::fileRequested, this, [this](const QString &path) { openDocument(path); });

    QMenu *edit = menuBar()->addMenu(QStringLiteral("&Edit"));
    for (const MenuItem &it : kEditMenu)
        edit->addAction(makeAction(it.id, QString::fromLatin1(it.text),
                                   it.shortcut ? QString::fromLatin1(it.shortcut) : QString()));

    QMenu *view = menuBar()->addMenu(QStringLiteral("&View"));
    view->addAction(makeAction(ID_EDIT_GRAPHICSPARAMETERS, QStringLiteral("&Viewport"), QStringLiteral("Ctrl+H")));
    view->addAction(makeAction(ID_VIEW_GRAPHICS, QStringLiteral("Redra&w data"), QStringLiteral("Ctrl+W")));
    view->addSeparator();

    QMenu *zoom = view->addMenu(QStringLiteral("Zoom"));
    for (const MenuItem &it : kZoomMenu) {
        if (!it.id) { zoom->addSeparator(); continue; }
        zoom->addAction(makeAction(it.id, QString::fromLatin1(it.text),
                                   it.shortcut ? QString::fromLatin1(it.shortcut) : QString()));
    }

    QMenu *translate = view->addMenu(QStringLiteral("Translate"));
    QMenu *changeX = translate->addMenu(QStringLiteral("Change Xmax, Xmin"));
    for (const MenuItem &it : kChangeXMenu)
        changeX->addAction(makeAction(it.id, QString::fromLatin1(it.text),
                                      it.shortcut ? QString::fromLatin1(it.shortcut) : QString()));
    QMenu *changeY = translate->addMenu(QStringLiteral("Change Ymax, Ymin"));
    for (const MenuItem &it : kChangeYMenu)
        changeY->addAction(makeAction(it.id, QString::fromLatin1(it.text),
                                      it.shortcut ? QString::fromLatin1(it.shortcut) : QString()));

    view->addSeparator();
    QAction *statusAction = new QAction(QStringLiteral("&Status Bar"), this);
    statusAction->setCheckable(true);
    statusAction->setChecked(true);
    connect(statusAction, &QAction::toggled, this, [this](bool on) { statusBar()->setVisible(on); });
    addDocumentFullScreen(this, m_mdi, view);
    view->addAction(statusAction);

    QAction *toolbarAction = new QAction(QStringLiteral("&Toolbar"), this);
    toolbarAction->setCheckable(true);
    toolbarAction->setChecked(true);
    connect(toolbarAction, &QAction::toggled, this, [this](bool on) {
        if (QToolBar *tb = findChild<QToolBar *>())
            tb->setVisible(on);
    });
    view->addAction(toolbarAction);

    QMenu *config = menuBar()->addMenu(QStringLiteral("&Config"));
    tmci18n::addLanguageMenu(config);   // язык интерфейса (новое)
    tmcskin::addThemeMenu(config);
    config->addSeparator();
    config->addAction(makeAction(ID_CONFIG_EDITOR, QStringLiteral("&Editor")));
    QMenu *color = config->addMenu(QStringLiteral("&Color"));
    for (const MenuItem &it : kColorMenu)
        color->addAction(makeAction(it.id, QString::fromLatin1(it.text)));
    config->addAction(makeAction(ID_CONFIG_FONT, QStringLiteral("&Font")));

    m_windowMenu = menuBar()->addMenu(QStringLiteral("&Window"));
    QAction *newWindow = new QAction(QStringLiteral("&New Window"), this);
    connect(newWindow, &QAction::triggered, this, [this]() {
        if (TmcDocumentWindow *d = activeDocument())
            openDocument(QString::fromLocal8Bit(d->doc->GetPathName()));
    });
    m_windowMenu->addAction(newWindow);
    QAction *cascade = m_windowMenu->addAction(QStringLiteral("&Cascade"));
    connect(cascade, &QAction::triggered, m_mdi, &QMdiArea::cascadeSubWindows);
    QAction *tile = m_windowMenu->addAction(QStringLiteral("&Tile"));
    connect(tile, &QAction::triggered, m_mdi, &QMdiArea::tileSubWindows);

    QMenu *help = menuBar()->addMenu(QStringLiteral("&Help"));
    help->addAction(makeAction(ID_APP_ABOUT, QStringLiteral("&About TMC_DN...")));
}

void MainWindow::createViewportPanel()
{
    m_viewport = new ViewportPanel(this);
    connect(m_viewport, &ViewportPanel::reported, this, [this](const QString &text) { onStatusText(0, text); });
    m_viewport->addChart(QStringLiteral("Polar pattern..."), "actionPolarPattern", [this]() { showPolarPattern(); });
    m_viewport->addChart(QStringLiteral("Pattern versus frequency (map)..."), "actionFrequencyMap", [this]() { showFrequencyMap(-1); });
    m_viewport->addChart(QStringLiteral("Directivity versus frequency..."), "actionDirectivity", [this]() { showFrequencyMap(FREQ_VIEW_DIRECTIVITY); });
    m_viewport->addChart(QStringLiteral("Phase pattern..."), "actionPhasePattern", [this]() { showPhasePattern(); });
    m_viewport->addChart(QStringLiteral("Emitter phases..."), "actionEmitters", [this]() { showEmitters(); });
    m_viewport->addChart(QStringLiteral("Open RCS..."), "actionViewportEcho", [this]() { onOpenEcho(); });
    m_viewport->addChart(QStringLiteral("Far sensor..."), "actionViewportFar", [this]() { onOpenFar(); });
    m_viewport->addGraphTools({
        [this]() {
            TmcDocumentWindow *d = activeDocument();
            if (!d)
                return QImage();
            const CSize size = d->view->FitSize();
            return d->widget->picture(QSize(size.cx, size.cy));
        },
        [this]() {
            TmcDocumentWindow *d = activeDocument();
            if (!d)
                return VectorPicture();
            const CSize size = d->view->FitSize();
            return viewPicture(d->view, d->widget->viewport(), QSize(size.cx, size.cy));
        },
        [this]() {
            TmcDocumentWindow *d = activeDocument();
            return d ? d->markers->graph() : MarkerGraph();
        },
        [this]() {
            TmcDocumentWindow *d = activeDocument();
            return d ? QString::fromLocal8Bit(d->doc->GetPathName()) : QString();
        }});
    m_viewport->addTools(GraphMarkers::createActions(this, [this]() {
        TmcDocumentWindow *d = activeDocument();
        return d ? d->markers : nullptr;
    }));
    tmcInstallLabels(this, [this]() {
        for (TmcDocumentWindow *d : m_documents)
            d->widget->viewport()->update();
        if (TmcDocumentWindow *d = activeDocument())
            TmcMarkerAccess::RefreshStatus(d->view);
    });
    m_viewport->addChoice(QStringLiteral("File name in the curve label"),
                          createFileLabelChoice(this, AfxGetApp()->GetProfileInt("Settings", "FileInLabel", tmclabel::SEVERAL), [this](int mode) {
                              AfxGetApp()->WriteProfileInt("Settings", "FileInLabel", mode);
                              for (TmcDocumentWindow *d : m_documents)
                                  d->widget->viewport()->update();
                          }), {}, nullptr);
    m_viewport->addChoice(QStringLiteral("task data"),
                          createTaskLabelChoice(this, AfxGetApp()->GetProfileInt("Settings", "TaskInLabel", tmclabel::SEVERAL), [this](int mode) {
                              AfxGetApp()->WriteProfileInt("Settings", "TaskInLabel", mode);
                              for (TmcDocumentWindow *d : m_documents)
                                  d->widget->viewport()->update();
                          }), {}, nullptr, true);
    m_viewport->addFlag(AutoFitScroll::createAction(this, AfxGetApp()->GetProfileInt("Settings", "AutoFit", 1) == 1, [this](bool on) {
        AfxGetApp()->WriteProfileInt("Settings", "AutoFit", on ? 1 : 0);
        for (TmcDocumentWindow *d : m_documents)
            d->widget->viewport()->update();
    }));
    // Пока ядро считает, файлы проверяются раз в секунду — тем же кодом вида, что и раз в 10 с.
    LiveRefresh *live = new LiveRefresh(AfxGetApp()->GetProfileInt("Settings", "LiveRefresh", 1) == 1,
        [this]() {
            for (TmcDocumentWindow *d : m_documents)
                if (d->sub->isVisible())
                    static_cast<CScrollView *>(d->view)->OnTimer(1);
        },
        [](bool on) { AfxGetApp()->WriteProfileInt("Settings", "LiveRefresh", on ? 1 : 0); }, this);
    m_viewport->addFlag(live->action());
}

/// @brief Читает рассчитанные решётки показываемых кривых документа.
/// @param[in] doc  документ
/// @return Решётки в порядке документа; пусто — идёт расчёт или данных нет. Кривые-выражения
///         пропускаются: своей решётки и фазы у них нет.
static std::vector<ArrayData> documentArrays(CTMCGROUTDoc *doc)
{
    std::vector<ArrayData> out;
    if (g_lTmcDnCalcRunning != 0 || !doc->pcDirectionalPattern)
        return out;
    for (int i = 0; i < doc->grdoc.nGraph; ++i) {
        const auto &g = doc->grdoc.psGraph[i];
        c2DArray &a = doc->pcDirectionalPattern[i];
        if (!g.OutFlag || g.nPoint <= 0 || g.pcExpr || a.IsError())
            continue;
        ArrayData d;
        d.id = i;
        d.freq = a.GetdFreqGHz();
        d.top = a.GetdMax();
        // FLT_MIN — КНД ещё не считался.
        d.directivity = a.GetKnd() > FLT_MIN ? a.GetKnd() : qQNaN();
        d.color = TmcPenColor(COLORREF(g.LineColor));
        d.name = tmcCurveName(doc->grdoc, i);
        for (int k = 0; k < a.GetnAngle(); ++k) {
            d.angle.push_back(a.GetdAngle(k) * 180 / 3.14159265358979323846);
            d.modulus.push_back(a.GetdAmplitudeDiagrNapr(k));
            // В нуле диаграммы arg F — шум округления, а не фаза.
            d.phase.push_back(a.GetdAmplitudeDiagrNapr(k) > 1e-9 ? a.GetdFazaDiagrNapr(k) : qQNaN());
        }
        for (int k = 0; k < a.GetnIzl(); ++k) {
            double x = 0, y = 0, amplitude = 0, phase = 0;
            a.GetIzl(k, &x, &y, &amplitude, &phase);
            d.x.push_back(x);
            d.y.push_back(y);
            d.amplitude.push_back(amplitude);
            d.excitation.push_back(phase);
        }
        out.push_back(d);
    }
    return out;
}

/// @brief Вычисляет отпечаток решёток документа для слежения за данными.
/// @param[in] doc  документ
/// @return Отпечаток данных графиков и фаз возбуждения; 0 — идёт расчёт.
static size_t documentStamp(CTMCGROUTDoc *doc)
{
    if (g_lTmcDnCalcRunning != 0)
        return 0;
    size_t h = tmcDocStamp(doc->grdoc);
    // Общий сдвиг фаз возбуждения модуль ДН не меняет — фазы учитываются отдельно.
    for (const ArrayData &a : documentArrays(doc))
        h = qHashBits(a.phase.data(), a.phase.size() * sizeof(double), qHashBits(a.excitation.data(), a.excitation.size() * sizeof(double), h));
    return h ? h : 1;
}

void MainWindow::showFrequencyMap(int view)
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    FrequencyMapSettings settings;
    settings.view = view >= 0 ? view : app->GetProfileInt("Settings", "FreqMapView", settings.view);
    settings.reference = app->GetProfileInt("Settings", "FreqMapReference", settings.reference);
    settings.depth = atof(app->GetProfileString("Settings", "FreqMapDepth", "40"));
    settings.level = atof(app->GetProfileString("Settings", "FreqMapLevel", "-3"));
    const auto save = [app](const FrequencyMapSettings &s) {
        app->WriteProfileInt("Settings", "FreqMapView", s.view);
        app->WriteProfileInt("Settings", "FreqMapReference", s.reference);
        app->WriteProfileString("Settings", "FreqMapDepth", QByteArray::number(s.depth).constData());
        app->WriteProfileString("Settings", "FreqMapLevel", QByteArray::number(s.level).constData());
    };
    (new FrequencyMapWindow([d]() { return documentArrays(d->doc); }, [d]() { return documentStamp(d->doc); }, settings, save, this))->show();
}

void MainWindow::showPhasePattern()
{
    if (TmcDocumentWindow *d = activeDocument())
        (new PhasePatternWindow([d]() { return documentArrays(d->doc); }, [d]() { return documentStamp(d->doc); }, this))->show();
}

void MainWindow::showEmitters()
{
    if (TmcDocumentWindow *d = activeDocument())
        (new EmitterWindow([d]() { return documentArrays(d->doc); }, [d]() { return documentStamp(d->doc); }, this))->show();
}

void MainWindow::showPolarPattern()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    PolarSettings settings;
    settings.scale = app->GetProfileInt("Settings", "PolarScale", settings.scale);
    settings.range = atof(app->GetProfileString("Settings", "PolarRange", "40"));
    settings.level = atof(app->GetProfileString("Settings", "PolarLevel", "-3"));
    settings.marks = app->GetProfileInt("Settings", "PolarMarks", 1) != 0;
    settings.up = app->GetProfileInt("Settings", "PolarUp", settings.up);
    settings.clockwise = app->GetProfileInt("Settings", "PolarClockwise", settings.clockwise) != 0;
    const auto save = [app](const PolarSettings &s) {
        app->WriteProfileInt("Settings", "PolarScale", s.scale);
        app->WriteProfileInt("Settings", "PolarMarks", s.marks);
        app->WriteProfileInt("Settings", "PolarUp", s.up);
        app->WriteProfileInt("Settings", "PolarClockwise", s.clockwise);
        app->WriteProfileString("Settings", "PolarRange", QByteArray::number(s.range).constData());
        app->WriteProfileString("Settings", "PolarLevel", QByteArray::number(s.level).constData());
    };
    const auto source = [d]() {
        QList<PolarPattern> out;
        for (const ArrayData &a : documentArrays(d->doc))
            out << PolarPattern{a.id, a.name, a.color, a.angle, a.modulus};
        return out;
    };
    (new PolarWindow(source, [d]() { return documentStamp(d->doc); }, settings, save, this))->show();
}

void MainWindow::createToolBar()
{
    QToolBar *tb = addToolBar(QStringLiteral("Toolbar"));
    tb->setMovable(false);
    tb->setIconSize(QSize(30, 30));    // новый набор: плитки 24 логических, крупнее для чтения

    for (const ToolItem &it : kToolBar) {
        if (!it.id) { tb->addSeparator(); continue; }
        QAction *a = m_actions.value(it.id, nullptr);
        if (!a) {
            a = makeAction(it.id, QString::fromLatin1(it.tip));
        }
        a->setIcon(theme::commandIcon(QString::fromLatin1(it.iconName)));
        a->setToolTip(QString::fromLatin1(it.tip));
        tb->addAction(a);
    }
}

void MainWindow::createStatusBar()
{
    // Текст по умолчанию — из строковой таблицы MFC (AFX_IDS_IDLEMESSAGE).
    m_statusMain = new QLabel(QStringLiteral("Ready"), this);
    m_statusExtra = new QLabel(QString(), this);
    statusBar()->addWidget(m_statusMain, 1);
    statusBar()->addPermanentWidget(m_statusExtra);
}

void MainWindow::putStatusText(int pane, const QString &text)
{
    onStatusText(pane, text);
}

void MainWindow::onStatusText(int pane, const QString &text)
{
    if (pane <= 0)
        m_statusMain->setText(text);
    else
        m_statusExtra->setText(text);
}

TmcDocumentWindow *MainWindow::activeDocument() const
{
    // activeSubWindow() пуст, когда главное окно не на переднем плане; currentSubWindow() помнит последнее.
    QMdiSubWindow *sub = m_mdi->activeSubWindow();
    if (!sub)
        sub = m_mdi->currentSubWindow();
    if (!sub)
        return nullptr;
    for (TmcDocumentWindow *d : m_documents) {
        if (d->sub == sub)
            return d;
    }
    return nullptr;
}

void MainWindow::dispatch(UINT commandId)
{
    // Печать — до карты вида: там она ведёт в пустой CScrollView::OnFilePrint
    // (в MFC печатал каркас), и кнопка «Печать» ничего не делала. Вид рисует
    // себя на принтер своим же OnDraw.
    if (commandId == ID_FILE_PRINT || commandId == ID_FILE_PRINT_PREVIEW
        || commandId == ID_FILE_PRINT_SETUP) {
        TmcDocumentWindow *pd = activeDocument();
        if (commandId == ID_FILE_PRINT_SETUP)
            tmcprint::pageSetup(this);
        else if (pd && commandId == ID_FILE_PRINT)
            tmcprint::printView(this, pd->view, QString::fromLocal8Bit(pd->doc->GetTitle()));
        else if (pd)
            tmcprint::previewView(this, pd->view, QString::fromLocal8Bit(pd->doc->GetTitle()));
        return;
    }

    // Сначала — вид активного окна: там живут обработчики Windows-версии.
    if (TmcDocumentWindow *d = activeDocument()) {
        MfcMessageMap map;
        d->view->TmcBuildMessageMap(map);
        if (map.call(commandId)) {
            updateCommandStates();
            d->widget->viewport()->update();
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
        // остаётся недоступным. Молчим, чтобы не пугать пользователя.
        break;
    }
}

void MainWindow::onNewDocument()
{
    // Как в MFC (CWinApp::OnFileNew): документ без пути, с заголовком
    // «<тип><номер>»; тип — из строковой таблицы Windows-версии
    // (IDR_TMCGROTYPE: "\nTMCRTOS\n..."). Как с пустым документом обращаться,
    // решает код документа Windows-версии — так же, как в TMCROS и TMCGROUT
    // (L-4, как в Linux-версии).
    static int counter = 0;
    openDocument(QString(), QStringLiteral("TMCRTOS%1").arg(++counter));
}

void MainWindow::onOpenDocument()
{
    // Фильтр — из строковой таблицы Windows-версии (IDR_TMCGROTYPE):
    // "*.dat;*.dop;*.$op". Второй пункт «все файлы» MFC добавляла сама.
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open"), QString(),
        QStringLiteral("TMCRTOS (*.dat *.dop *.$op);;") + tmci18n::tr("ЭПР: сигналы на входах (*.t)", "RCS: port signals (*.t)")
            + QStringLiteral(";;All Files (*.*)"));
    if (!path.isEmpty())
        openDocument(path);
}

void MainWindow::onOpenAllFrequencies()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tmci18n::tr("Выберите файл любой частоты", "Choose the file of any frequency"), QString(),
        QStringLiteral("TMCRTOS (*MHz.dat)"));
    if (!path.isEmpty())
        openAllFrequencies(path);
}

void MainWindow::openAllFrequencies(const QString &path)
{
    const QList<FrequencyFile> files = frequencyFiles(path);
    QString error;
    if (files.isEmpty())
        error = tmci18n::tr("Это не файл многочастотного расчёта: ядро называет такие файлы <имя>_<частота>MHz.DAT.\n%1",
                            "This is not a file of a multi-frequency calculation: the kernel names them <name>_<frequency>MHz.DAT.\n%1")
                    .arg(QDir::toNativeSeparators(path));
    const QString document = files.isEmpty() ? QString() : writeFrequencyDocument(path, files, &error);
    if (document.isEmpty())
        QMessageBox::warning(this, windowTitle(), error);
    else
        openDocument(document);
}

void MainWindow::onOpenEcho()
{
    const QString path = EchoWindow::chooseFile(this);
    if (!path.isEmpty())
        openEcho(path);
}

void MainWindow::openEcho(const QString &path)
{
    EchoSeries series;
    if (!EchoWindow::addTo(series, path, this))
        return;
    m_recent->add(path);
    CWinApp *app = AfxGetApp();
    EchoSettings settings;
    settings.view = app->GetProfileInt("Settings", "EchoView", settings.view);
    settings.unit = app->GetProfileInt("Settings", "EchoUnit", settings.unit);
    settings.range = atof(app->GetProfileString("Settings", "EchoRange", "40"));
    settings.geometry = app->GetProfileInt("Settings", "EchoGeometry", 1) != 0;
    const auto save = [app](const EchoSettings &s) {
        app->WriteProfileInt("Settings", "EchoGeometry", s.geometry);
        app->WriteProfileInt("Settings", "EchoView", s.view);
        app->WriteProfileInt("Settings", "EchoUnit", s.unit);
        app->WriteProfileString("Settings", "EchoRange", QByteArray::number(s.range).constData());
    };
    (new EchoWindow(series, settings, save, this))->show();
}

void MainWindow::onOpenFar()
{
    QString path;
    if (TmcDocumentWindow *d = activeDocument())
        for (int i = 0; i < d->doc->grdoc.nGraph && path.isEmpty(); ++i) {
            const char *name = d->doc->grdoc.psGraph[i].szFileName;
            const QString file = name && *name ? QFileInfo(QString::fromLocal8Bit(name)).absoluteFilePath() : QString();
            if (!file.isEmpty() && frequencyFiles(file).size() > 1)
                path = file;
        }
    if (path.isEmpty())
        path = QFileDialog::getOpenFileName(this, tmci18n::tr("Выберите файл ДН любой частоты", "Choose the pattern file of any frequency"), QString(),
                                            QStringLiteral("TMCRTOS (*MHz.dat)"));
    if (!path.isEmpty())
        openFar(path);
}

void MainWindow::openFar(const QString &path)
{
    CWinApp *app = AfxGetApp();
    FarSettings s;
    s.r = atof(app->GetProfileString("Settings", "FarDistance", "10"));
    s.angles = QString::fromLocal8Bit(static_cast<const char *>(app->GetProfileString("Settings", "FarAngles", "0")));
    s.arc = app->GetProfileInt("Settings", "FarArc", 1) != 0;
    s.from = atof(app->GetProfileString("Settings", "FarArcFrom", "-90"));
    s.to = atof(app->GetProfileString("Settings", "FarArcTo", "90"));
    s.step = atof(app->GetProfileString("Settings", "FarArcStep", "1"));
    s.pulse = app->GetProfileInt("Settings", "FarPulse", 0);
    const auto save = [app](const FarSettings &v) {
        app->WriteProfileString("Settings", "FarDistance", QByteArray::number(v.r).constData());
        app->WriteProfileString("Settings", "FarAngles", v.angles.toLocal8Bit().constData());
        app->WriteProfileInt("Settings", "FarArc", v.arc);
        app->WriteProfileString("Settings", "FarArcFrom", QByteArray::number(v.from).constData());
        app->WriteProfileString("Settings", "FarArcTo", QByteArray::number(v.to).constData());
        app->WriteProfileString("Settings", "FarArcStep", QByteArray::number(v.step).constData());
        app->WriteProfileInt("Settings", "FarPulse", v.pulse);
    };
    (new FarWindow(farSource(path), s, save, [this](const QString &file, bool arc) { showFar(file, arc); }, this))->show();
}

void MainWindow::showFar(const QString &file, bool arc)
{
    CWinApp *app = AfxGetApp();
    // Открытые окна этого же расчёта перечитают файлы сами.
    const auto open = [this, &file](const char *name) {
        for (QDialog *w : findChildren<QDialog *>(QLatin1String(name)))
            if (w->property("farFile").toString() == file) {
                w->raise();
                return true;
            }
        return false;
    };
    const auto files = [file]() { return QStringList{file}; };
    const auto show = [&file](QDialog *w) {
        w->setProperty("farFile", file);
        w->setWindowTitle(w->windowTitle() + QStringLiteral(" — ") + QFileInfo(file).completeBaseName());
        w->show();
    };
    if (!open("sensorWindow")) {
        SensorSettings s;
        s.plot = app->GetProfileInt("Settings", "SensorPlot", 0);
        s.amplitude = atof(app->GetProfileString("Settings", "SensorInputAmplitude", "0"));
        s.floor = atof(app->GetProfileString("Settings", "SensorFloor", "-40"));
        show(new SensorWindow(files, s, [app](const SensorSettings &v) {
            app->WriteProfileInt("Settings", "SensorPlot", v.plot);
            app->WriteProfileString("Settings", "SensorInputAmplitude", QByteArray::number(v.amplitude).constData());
            app->WriteProfileString("Settings", "SensorFloor", QByteArray::number(v.floor).constData());
        }, this));
    }
    if (arc && !open("arcWindow")) {
        ArcSettings s;
        s.view = app->GetProfileInt("Settings", "SensorArcView", s.view);
        s.show = app->GetProfileInt("Settings", "SensorArcShow", s.show);
        s.depth = atof(app->GetProfileString("Settings", "SensorArcDepth", "40"));
        s.marks = app->GetProfileInt("Settings", "SensorArcMarks", 1) != 0;
        s.amplitude = atof(app->GetProfileString("Settings", "SensorInputAmplitude", "0"));
        show(new ArcWindow(files, s, [app](const ArcSettings &v) {
            app->WriteProfileInt("Settings", "SensorArcView", v.view);
            app->WriteProfileInt("Settings", "SensorArcShow", v.show);
            app->WriteProfileString("Settings", "SensorArcDepth", QByteArray::number(v.depth).constData());
            app->WriteProfileInt("Settings", "SensorArcMarks", v.marks);
            app->WriteProfileString("Settings", "SensorInputAmplitude", QByteArray::number(v.amplitude).constData());
        }, this));
    }
}

void MainWindow::openDocument(const QString &path, const QString &newTitle)
{
    if (!path.isEmpty()) {
        // Как в MFC (CDocument::OnOpenDocument): файла нет — сообщение, документ не
        // создаётся. Раньше открывалось пустое окно и рядом появлялся служебный
        // файл (Т-29). Путь с буквами вне кодовой страницы Windows код документа
        // открыл бы не тот (café -> cafe, Т-20) — тоже не открываем.
        if (!QFileInfo(path).isFile()) {
            QMessageBox::warning(this, windowTitle(),
                tmci18n::tr("Файл не найден:\n%1", "File not found:\n%1").arg(QDir::toNativeSeparators(path)));
            return;
        }
        // Сигналы на входах документом TMC_DN не бывают: по ним строится ЭПР.
        if (QFileInfo(path).suffix().compare(QLatin1String("t"), Qt::CaseInsensitive) == 0) {
            openEcho(path);
            return;
        }
        if (!tmcui::pathFitsCodePage(QFileInfo(path).absoluteFilePath())) {
            QMessageBox::warning(this, windowTitle(),
                tmci18n::tr("Путь к файлу не читается в этой версии Windows "
                            "(нужна Windows 10 версии 1903 или новее):\n%1",
                            "The file path cannot be read in this version of Windows "
                            "(Windows 10 version 1903 or newer is needed):\n%1").arg(QDir::toNativeSeparators(path)));
            return;
        }
    }
    const QString title = path.isEmpty() ? newTitle : QFileInfo(path).fileName();
    TmcDocumentWindow *d = new TmcDocumentWindow;
    d->doc = CTMCGROUTDoc::TmcCreate();
    if (!path.isEmpty())
        d->doc->SetPathName(path.toLocal8Bit().constData());
    d->doc->SetTitle(title.toLocal8Bit().constData());

    d->view = CTMCGROUTView::TmcCreate();
    d->view->m_pDocument = d->doc;

    d->widget = new DnViewWidget(this);
    d->widget->setView(d->view);
    CTMCGROUTView *v = d->view;
    new AutoFitScroll(d->widget, [v]() { const CSize s = v->FitSize(); return QSize(s.cx, s.cy); }, [v]() {
        const CSize total = v->GetTotalSize();
        v->SetScrollSizes(MM_HIMETRIC, total, CSize(total.cx / 2, total.cy / 2), CSize(total.cx / 50, total.cy / 50));
    });
    connect(d->widget, &MfcViewWidget::statusTextChanged, this, &MainWindow::onStatusText);
    d->markers = new GraphMarkers(d->widget, &v->markers, [v]() { return g_lTmcDnCalcRunning != 0 ? MarkerGraph() : tmcMarkerGraph(v, false); });
    connect(d->markers, &GraphMarkers::reported, this, [this](const QString &text) { onStatusText(0, text); });

    d->sub = m_mdi->addSubWindow(d->widget);
    d->sub->setWindowIcon(theme::appIcon());   // иконка программы (вариант A)
    d->sub->setWindowTitle(title);
    d->sub->setAttribute(Qt::WA_DeleteOnClose, false);
    d->widget->show();
    // В Windows-версии дочернее окно создаётся развёрнутым (стиль WS_MAXIMIZE
    // в CChildFrame::PreCreateWindow) — повторяем.
    d->sub->showMaximized();

    // Подложка области рисования — цвет фона из документа (в Windows его давало
    // само окно; документ хранит тот же цвет).
    d->doc->ReadGraphParametersDefault();
    d->doc->ReadGraphParameters();
    d->widget->setDocumentBackground(QColor(int(GetRValue(d->doc->scBackgoundColor)),
                                            int(GetGValue(d->doc->scBackgoundColor)),
                                            int(GetBValue(d->doc->scBackgoundColor))));

    // Вид читает документ и считает диаграмму — тот же порядок, что в MFC.
    // Сам расчёт идёт в отдельном потоке, поверх него показывается окно
    // прогресса (CThreadCalcDirPat); всё это внутри OnInitialUpdate вида.
    d->widget->initialUpdate();

    // Документ хранит только имена файлов: пока задание не посчитано, график пуст — надпись говорит почему.
    new MissingNote(d->widget->viewport(), path, [d]() { return tmcMissingData(d->doc->grdoc); },
                    [this](const QString &other) { openDocument(other); }, [v, d]() { return tmcPlotRect(v, d->widget); });
    // Щелчок по ошибке в подписи кривой открывает пояснение.
    new CurveErrors(d->widget, [v]() {
        return TmcMarkerAccess::Faults(v, [](const auto &) { return QString(); });
    });

    m_documents.append(d);
    if (!path.isEmpty())
        m_recent->add(path);
    updateMenuForDocument();
    // В строке состояния Windows-версия держит "Ready" — имя файла видно
    // в заголовке окна, повторять его не нужно.
}

void MainWindow::onCloseDocument()
{
    if (QMdiSubWindow *sub = m_mdi->activeSubWindow())
        sub->close();
}

void MainWindow::onAbout()
{
    tmcabout::show(this, QStringLiteral("About TMC_DN"),
                   QStringLiteral("TMC_DN"),
                   QStringLiteral("Просмотр диаграмм направленности "
                                  "пакета TMC Suite."));
}

void MainWindow::onSubWindowActivated(QMdiSubWindow *)
{
    updateMenuForDocument();
}

void MainWindow::updateMenuForDocument()
{
    // В Windows-версии при отсутствии документа показывалось короткое меню
    // (IDR_MAINFRAME). Здесь тот же смысл: команды документа недоступны.
    const bool hasDoc = activeDocument() != nullptr;
    for (QMap<UINT, QAction *>::iterator it = m_actions.begin(); it != m_actions.end(); ++it) {
        const UINT id = it.key();
        const bool always = (id == ID_FILE_NEW || id == ID_FILE_OPEN ||
                             id == ID_APP_EXIT || id == ID_APP_ABOUT);
        it.value()->setEnabled(always || hasDoc);
    }
    m_viewport->setDocumentOpen(hasDoc);
}

void MainWindow::updateCommandStates()
{
    // Как в MFC перед показом меню: спрашиваем у вида активного окна, какие
    // команды сейчас доступны и какие включены, и переносим ответ на пункты
    // меню и кнопки панели.
    TmcDocumentWindow *d = activeDocument();
    tmccmd::updateActions(m_actions, d ? static_cast<CObject *>(d->view) : nullptr);
}
