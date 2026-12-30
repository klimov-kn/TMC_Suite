/// @file mainwindow.cpp
/// @brief Главное окно TMCGROUT: таблицы меню и панели, открытие документов, передача команд виду, печать.
///
/// Часть модуля «Вьювер TMCGROUT». Описание методов — в `mainwindow.h`.
/// @see https://www.tamic.ru/docs/code/tmcgrout.html#commands
#include "fullscreen.h"
#include "aboutbox.h"
#include "mainwindow.h"

#include <QSet>
#include <QActionGroup>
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
#include <QToolBar>

#include "filedrop.h"
#include "mfcviewwidget.h"
#include "welcomepanel.h"
#include "printsupport.h"
#include "recentfiles.h"
#include "pathcheck.h"
#include <QDir>
#include "commandupdate.h"
#include "theme.h"
#include "i18n/tmci18n.h"
#include "mousewatchdog.h"
#include "windowplacement.h"
#include "curvewindow.h"
#include "elementwindows.h"
#include "faultwindow.h"
#include "matchwindow.h"
#include "networkwindow.h"
#include "balancewindow.h"
#include "familywindow.h"
#include "referencewindow.h"
#include "sensortools.h"
#include "smithwindow.h"
#include "TmcPowerBalance.h"
#include "autofit.h"
#include "liverefresh.h"
#include "missingnote.h"
#include "viewpicture.h"
#include "viewportpanel.h"

// Классы, перенесённые из Windows-версии: документ, вид и рамка окна.
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "MainFrm.h"
#include "TmcPhaseView.h"
#include "docstamp.h"
#include "markerlink.h"
#include "resource.h"

// Д-8: способ разворота фазы в графиках-выражениях (tmcgrexpression.cpp Windows-версии):
// 0 — фаза монотонно убывает (по умолчанию, как было), 1 — стандартный разворот с порогом π.
/// Способ разворота фазы кривых-выражений (определён в `tmcgrexpression.cpp`); меняет флажок меню Config.
extern int g_nTmcPhaseUnwrap;

// Разметка диалогов из dialogs/dialog_registry.cpp (порождён rc2ui):
// заполняет таблицы слоя совместимости — «диалог -> разметка» и
// «номер элемента -> имя».
/// @brief Регистрирует разметку диалогов TMCGROUT в слое совместимости (определена в `dialogs/dialog_registry.cpp`).
void TmcInstallDialogs_tmcgrout();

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

// В ресурсе перед первым пунктом стоит разделитель, но Windows его не рисует
// (в меню на снимке первый пункт — Characteristics), поэтому не повторяем.
/// Меню Edit.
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
    { ID_VIEW_CHANGEXMAXXMIN_DECRIMENT, "Decrement", "Left" },
    { ID_VIEW_CHANGEXMAXXMIN_INCREMENT, "Increment", "Right" },
    { ID_VIEW_TRANSLATE_HOME,           "Home",      "Home" },
    { ID_VIEW_TRANSLATE_END,            "End",       "End" },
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

// Панель инструментов — порядок кнопок и разделителей из секции TOOLBAR
// ресурса IDR_MAINFRAME. Подсказки — из строковой таблицы (часть после \n).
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
    { ID_FILE_OPEN,                     "ID_FILE_OPEN",                     "Open" },
    { 0, nullptr, nullptr },
    { ID_EDIT_ADDCHARACTERISTICS,       "ID_EDIT_ADDCHARACTERISTICS",       "Add new S-matrix" },
    { ID_EDIT_DOCUMENT,                 "ID_EDIT_DOCUMENT",                 "Edit parameters" },
    { 0, nullptr, nullptr },
    { ID_EDIT_GRAPHICSPARAMETERS,       "ID_EDIT_GRAPHICSPARAMETERS",       "Viewport" },
    { ID_VIEW_GRAPHICS,                 "ID_VIEW_GRAPHICS",                 "Update data" },
    { 0, nullptr, nullptr },
    { ID_VIEW_RESIZECTRLR,              "ID_VIEW_RESIZECTRLR",              "Resize viewport" },
    { 0, nullptr, nullptr },
    { ID_VIEW_ZOOM_ZOOMP,               "ID_VIEW_ZOOM_ZOOMP",               "Zoom +" },
    { ID_VIEW_ZOOM_ZOOMXP,              "ID_VIEW_ZOOM_ZOOMXP",              "Zoom +X" },
    { ID_VIEW_ZOOM_ZOOMYP,              "ID_VIEW_ZOOM_ZOOMYP",              "Zoom +Y" },
    { ID_VIEW_ZOOM_ZOOM,                "ID_VIEW_ZOOM_ZOOM",                "Zoom -" },
    { ID_VIEW_ZOOM_ZOOMX,               "ID_VIEW_ZOOM_ZOOMX",               "Zoom -X" },
    { ID_VIEW_ZOOM_ZOOMY,               "ID_VIEW_ZOOM_ZOOMY",               "Zoom -Y" },
    { 0, nullptr, nullptr },
    { ID_VIEW_RESIZEWINDOW,             "ID_VIEW_RESIZEWINDOW",             "Resize  window" },
    { ID_VIEW_AUTOXSIZE,                "ID_VIEW_AUTOXSIZE",                "Auto size along X axies" },
    { ID_VIEW_AUTOYSIZE,                "ID_VIEW_AUTOYSIZE",                "Auto size along Y axies" },
    { 0, nullptr, nullptr },
    { ID_VIEW_TRANSLATE_HOME,           "ID_VIEW_TRANSLATE_HOME",           "Change Xmin auto" },
    { ID_VIEW_TRANSLATE_END,            "ID_VIEW_TRANSLATE_END",            "Change Xmax auto" },
    { ID_VIEW_CHANGEXMAXXMIN_DECRIMENT, "ID_VIEW_CHANGEXMAXXMIN_DECRIMENT", "Decrement Xmin and Xmax" },
    { ID_VIEW_CHANGEXMAXXMIN_INCREMENT, "ID_VIEW_CHANGEXMAXXMIN_INCREMENT", "Increment Xmin and Xmax" },
    { ID_VIEW_CHANGEYMAXYMIN_DECREMENT, "ID_VIEW_CHANGEYMAXYMIN_DECREMENT", "Decrement Ymin and Ymax" },
    { ID_VIEW_CHANGEYMAXYMIN_INCREMENT, "ID_VIEW_CHANGEYMAXYMIN_INCREMENT", "Increment Ymin and Ymax" },
    { 0, nullptr, nullptr },
    { ID_FILE_PRINT,                    "ID_FILE_PRINT",                    "Print" },
    { ID_APP_ABOUT,                     "ID_APP_ABOUT",                     "About" },
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    // Пиктограммы собраны в статическую библиотеку. Компоновщик выбрасывает
    // инициализатор ресурсов, если на него никто не ссылается, поэтому зовём
    // его явно — иначе панель окажется без картинок.
    Q_INIT_RESOURCE(tmcgrout);

    // Разметка диалогов (dialogs/dialog_registry.cpp, порождён rc2ui).
    // Вызов явный по той же причине, что и Q_INIT_RESOURCE: файл лежит в
    // статической библиотеке, и без ссылки на него компоновщик его не подключит —
    // диалоги остались бы без разметки.
    TmcInstallDialogs_tmcgrout();

    // Заголовок — как в ресурсах Windows-версии (строка IDR_MAINFRAME).
    // Имя открытого документа Qt добавит сам, когда дочернее окно развёрнуто.
    setWindowTitle(QStringLiteral("Tamic S-matrix Output Characteristics Viewer"));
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
    // Хозяин строки состояния — виджет активного документа: его назначают
    // openDocument и onSubWindowActivated.
    m_frame = new CMainFrame();
    m_frame->m_wndStatusBar.SetHost(nullptr);
    AfxGetApp()->m_pMainWnd = m_frame;

    resize(1100, 780);

    // Положение окна запоминается между запусками — как это делал
    // каркас MFC. Иначе окно каждый раз появляется в новом месте.
    tmcui::keepPlacement(this);

    // Защита от «залипшего» захвата мыши дочерним окном: без неё
    // программа может перестать отвечать после перетаскивания.
    tmcui::installMouseGrabWatchdog(this);
    updateMenuForDocument();

    m_recent->showIn(new WelcomePanel(m_mdi, [this]() { onOpenDocument(); }));
    filedrop::Options drop;
    drop.suffixes = {QStringLiteral("soc"), QStringLiteral("$oc"), QStringLiteral("s"), QStringLiteral("s2p"), QStringLiteral("s4p"), QStringLiteral("s6p"), QStringLiteral("s8p"), QStringLiteral("tab")};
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
        // (они дети окна), и в своём деструкторе виджет-хозяин обращается к
        // виду: если вид уже удалён, это обращение к освобождённой памяти —
        // программа падала при выходе.
        if (d->widget)
            d->widget->setView(nullptr);
        delete d->view;
        delete d->doc;
        delete d;
    }
    delete m_frame;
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
    }

    // Список недавних файлов. В Windows-версии его вёл каркас MFC и показывал
    // в меню File перед «Exit» — здесь то же место и тот же порядок.
    m_recent = new TmcRecentFiles(this);
    {
        const QList<QAction *> items = file->actions();
        QAction *beforeExit = nullptr;
        for (int i = items.size() - 1; i >= 0; --i) {
            if (items.at(i)->isSeparator()) { beforeExit = items.at(i); break; }
        }
        m_recent->attachToMenu(file, beforeExit);
        m_recent->load();
        connect(m_recent, &TmcRecentFiles::fileRequested,
                this, &MainWindow::openDocument);
    }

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
    help->addAction(makeAction(ID_APP_ABOUT, QStringLiteral("&About TMCGROUT...")));
}

void MainWindow::createViewportPanel()
{
    m_viewport = new ViewportPanel(this);
    connect(m_viewport, &ViewportPanel::reported, this, [this](const QString &text) { onStatusText(0, text); });
    m_viewport->setGraphKinds({{"Амплитуда |S| от частоты", "Amplitude |S| against frequency", "IDC_GREDIT_SFILENAME3"},
                               {"Ослабление L = −20·lg|S| от частоты, дБ", "Attenuation L = -20 lg|S| against frequency, dB", "IDC_GREDIT_SFILENAME2"},
                               {"Фаза S от частоты, градусы", "Phase of S against frequency, degrees", "IDC_GREDIT_SFILENAME5"},
                               {"Фаза S от частоты, радианы", "Phase of S against frequency, radians", "IDC_GREDIT_SFILENAME4"},
                               {"КСВ от частоты", "VSWR against frequency", "IDC_GRPAR_YSKSV1"}});
    m_viewport->addChart(QStringLiteral("Smith chart..."), "actionSmithChart", [this]() { showSmithChart(); });
    m_viewport->addChart(QStringLiteral("S21 on a polar chart..."), "actionPolarElements", [this]() { showPolarElements(); });
    m_viewport->addChart(QStringLiteral("|S| in dB and phase together..."), "actionTwoAxes", [this]() { showTwoAxes(); });
    m_viewport->addChart(QStringLiteral("Z, Y, ABCD, non-reciprocity..."), "actionNetwork", [this]() { showNetwork(); });
    m_viewport->addChart(QStringLiteral("Matching analysis..."), "actionMatching", [this]() { showMatching(); });
    m_viewport->addChart(QStringLiteral("Distance to a discontinuity (from S11)..."), "actionFault", [this]() { showFault(); });
    m_viewport->addChart(QStringLiteral("Family of curves over N, B, nu..."), "actionFamily", [this]() { showFamily(); });
    m_viewport->addChart(QStringLiteral("Power balance and efficiency..."), "actionBalance", [this]() { showBalance(); });
    m_viewport->addChart(QStringLiteral("Comparison with the exact solution..."), "actionReference", [this]() { showReference(); });
    m_viewport->addChart(QStringLiteral("Phase difference of two curves..."), "actionPhaseDifference", [this]() { showPhaseDifference(); });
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
    // Д-8: флажок разворота фазы; выбор хранится в настройках программы.
    QAction *unwrap = new QAction(QStringLiteral("Phase unwrapping: standard (threshold pi)"), this);
    unwrap->setObjectName(QStringLiteral("actionPhaseUnwrap"));
    unwrap->setCheckable(true);
    g_nTmcPhaseUnwrap = (AfxGetApp()->GetProfileInt("Settings", "PhaseUnwrap", 0) == 1) ? 1 : 0;
    unwrap->setChecked(g_nTmcPhaseUnwrap == 1);
    connect(unwrap, &QAction::toggled, this, [this](bool on) {
        g_nTmcPhaseUnwrap = on ? 1 : 0;
        AfxGetApp()->WriteProfileInt("Settings", "PhaseUnwrap", g_nTmcPhaseUnwrap);
        if (activeDocument())
            dispatch(ID_VIEW_GRAPHICS);   // перерисовать графики активного окна
    });
    m_viewport->addFlag(unwrap);
    createPhaseChoice(unwrap);
    tmcInstallLabels(this, [this]() {
        for (TmcDocumentWindow *d : m_documents)
            d->widget->viewport()->update();
        if (TmcDocumentWindow *d = activeDocument())
            TmcMarkerAccess::RefreshStatus(d->view);
    });
    MfcViewWidget::statusDecoder = tmcDrawnText;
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

void MainWindow::createPhaseChoice(QAction *unwrapAction)
{
    /// @brief Строка списка: вид фазы, имя объекта, подпись.
    struct Item
    {
        /// Вид фазы.
        TmcPhaseView view;
        /// Имя объекта действия.
        const char *name;
        /// Подпись.
        const char *text;
    };
    static const Item items[] = {
        { TMC_PHASE_LEGACY,     "actionPhaseViewLegacy",     "As before" },
        { TMC_PHASE_WRAPPED,    "actionPhaseViewWrapped",    "-180 ... +180 deg" },
        { TMC_PHASE_CONTINUOUS, "actionPhaseViewContinuous", "Continuous" },
        { TMC_PHASE_DELAY,      "actionPhaseViewDelay",      "Group delay, ns" },
        { TMC_PHASE_DEVIATION,  "actionPhaseViewDeviation",  "Deviation from linear phase" },
    };
    const int saved = AfxGetApp()->GetProfileInt("Settings", "PhaseView", TMC_PHASE_LEGACY);
    g_nTmcPhaseView = saved >= TMC_PHASE_LEGACY && saved <= TMC_PHASE_DEVIATION ? saved : TMC_PHASE_LEGACY;

    QActionGroup *group = new QActionGroup(this);
    group->setObjectName(QStringLiteral("phaseView"));
    for (const Item &it : items) {
        QAction *a = new QAction(QString::fromLatin1(it.text), this);
        a->setObjectName(QString::fromLatin1(it.name));
        a->setCheckable(true);
        a->setChecked(it.view == g_nTmcPhaseView);
        group->addAction(a);
        const int view = it.view;
        connect(a, &QAction::triggered, this, [this, view, unwrapAction]() {
            g_nTmcPhaseView = view;
            AfxGetApp()->WriteProfileInt("Settings", "PhaseView", view);
            unwrapAction->setEnabled(view == TMC_PHASE_LEGACY);
            // Настройка общая: перестраиваются все окна; ось на фазу переключает только активное.
            // В окне «Параметры окна» величину оси Y выбрал сам пользователь — она остаётся.
            TmcDocumentWindow *active = activeDocument();
            for (TmcDocumentWindow *d : m_documents) {
                if (!d->sub->isVisible())
                    continue;
                d->view->TmcPhaseViewChanged(d == active && view != TMC_PHASE_LEGACY && !m_viewport->applying());
                d->widget->viewport()->update();
            }
            updateCommandStates();
        });
    }
    // Остальные виды разворачивают фазу сами — прежний флажок на них не действует.
    unwrapAction->setEnabled(g_nTmcPhaseView == TMC_PHASE_LEGACY);
    // Фаза в градусах; радианы, если они уже выбраны, остаются.
    m_viewport->addChoice(QStringLiteral("Phase view"), group,
                          {QStringLiteral("IDC_GREDIT_SFILENAME5"), QStringLiteral("IDC_GREDIT_SFILENAME4")}, unwrapAction);
}

/// @brief Собирает фазы показываемых кривых документа: абсцисса — частота, ГГц; фаза — градусы.
/// @param[in] doc  графики документа
/// @return Кривые с данными в порядке документа; имя — подпись или номер кривой.
static std::vector<PhaseCurve> phaseCurves(const TMC_GR_DOC &doc)
{
    std::vector<PhaseCurve> curves;
    for (int i = 0; i < doc.nGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (!g.OutFlag || g.nPoint <= 0 || !g.pFreq)
            continue;
        PhaseCurve c;
        c.name = tmcCurveName(doc, i);
        for (int j = 0; j < g.nPoint; ++j)
            c.x.push_back(g.pFreq[j] * 1e-9);
        c.phase = TmcPhaseCurve(g, g.nPoint, false, false);
        curves.push_back(c);
    }
    return curves;
}

void MainWindow::showPhaseDifference()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    const auto source = [d]() { return phaseCurves(d->doc->grdoc); };
    const auto stamp = [d]() { return tmcDocStamp(d->doc->grdoc); };
    (new PhaseDifferenceWindow(source, stamp, []() { return tmci18n::tr("Частота, ГГц", "Frequency, GHz"); },
         []() { return tmci18n::tr("arg A - arg B. Плюс: фаза A опережает фазу B (множитель времени exp(+jwt)).",
                     "arg A - arg B. Positive: the phase of A leads that of B (time factor exp(+jwt))."); },
         this))->show();
}

/// @brief Собирает кривые отражения документа: вход и мода приёмника совпадают с возбуждёнными.
/// @param[in] doc  графики документа
/// @return Показываемые кривые с данными; остальные показываемые — в списке имён `skipped`.
static SmithData smithCurves(const TMC_GR_DOC &doc)
{
    SmithData data;
    for (int i = 0; i < doc.nGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (!g.OutFlag || g.nPoint <= 0 || !g.pFreq)
            continue;
        RoundCurve c;
        c.id = i;
        c.name = tmcCurveName(doc, i);
        // У выражения над S-параметрами есть модуль и фаза, но сопротивления оно не имеет.
        if (!g.pSmatr || g.pcExpr || g.nInp1 != g.nInp2 || g.nMod1 != g.nMod2) {
            data.skipped << c.name;
            continue;
        }
        c.color = TmcPenColor(COLORREF(g.LineColor));
        for (int j = 0; j < g.nPoint; ++j) {
            c.param.push_back(g.pFreq[j] * 1e-9);
            c.point.emplace_back(double(g.pSmatr[j].x), double(g.pSmatr[j].y));
        }
        data.curves << c;
    }
    return data;
}

void MainWindow::showSmithChart()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    SmithSettings settings;
    settings.grid = app->GetProfileInt("Settings", "SmithGrid", settings.grid);
    settings.vswr = atof(app->GetProfileString("Settings", "SmithVswr", "2"));
    settings.z0 = atof(app->GetProfileString("Settings", "SmithZ0", "0"));
    const auto save = [app](const SmithSettings &s) {
        app->WriteProfileInt("Settings", "SmithGrid", s.grid);
        app->WriteProfileString("Settings", "SmithVswr", QByteArray::number(s.vswr).constData());
        app->WriteProfileString("Settings", "SmithZ0", QByteArray::number(s.z0, 'g', 10).constData());
    };
    (new SmithWindow([d]() { return smithCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                     settings, save, this))->show();
}

/// @brief Собирает элементы S документа для анализа согласования.
/// @param[in] doc  графики документа
/// @return Показываемые кривые с данными, кроме выражений.
static std::vector<MatchCurve> matchCurves(const TMC_GR_DOC &doc)
{
    std::vector<MatchCurve> curves;
    for (int i = 0; i < doc.nGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (!g.OutFlag || g.nPoint <= 0 || !g.pFreq || !g.pSmatr || g.pcExpr)
            continue;
        MatchCurve c;
        c.id = i;
        c.name = tmcCurveName(doc, i);
        c.color = TmcPenColor(COLORREF(g.LineColor));
        c.reflection = g.nInp1 == g.nInp2 && g.nMod1 == g.nMod2;
        c.input = g.nInp2;
        c.mode = g.nMod2;
        for (int j = 0; j < g.nPoint; ++j) {
            c.freq.push_back(g.pFreq[j] * 1e-9);
            c.s.emplace_back(double(g.pSmatr[j].x), double(g.pSmatr[j].y));
        }
        c.power = TmcColumnPower(g.szFileName, g.nInp2, g.nMod2, g.pFreq, g.nPoint);
        curves.push_back(c);
    }
    return curves;
}

void MainWindow::showMatching()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    const auto number = [app](const char *key, double fallback) {
        return atof(app->GetProfileString("Settings", key, QByteArray::number(fallback).constData()));
    };
    MatchSettings settings;
    settings.view = app->GetProfileInt("Settings", "MatchView", settings.view);
    settings.levelReflection = number("MatchLevelReflection", settings.levelReflection);
    settings.levelTransmission = number("MatchLevelTransmission", settings.levelTransmission);
    settings.marks = app->GetProfileInt("Settings", "MatchMarks", 1) != 0;
    settings.width = number("MatchWidth", settings.width);
    settings.eps = number("MatchEps", settings.eps);
    const auto save = [app](const MatchSettings &s) {
        const auto put = [app](const char *key, double v) {
            app->WriteProfileString("Settings", key, QByteArray::number(v, 'g', 10).constData());
        };
        app->WriteProfileInt("Settings", "MatchView", s.view);
        put("MatchLevelReflection", s.levelReflection);
        put("MatchLevelTransmission", s.levelTransmission);
        app->WriteProfileInt("Settings", "MatchMarks", s.marks);
        put("MatchWidth", s.width);
        put("MatchEps", s.eps);
    };
    (new MatchWindow([d]() { return matchCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                     settings, save, this))->show();
}

/// @brief Файлы данных документа без повторов.
/// @param[in] doc  графики документа
/// @return Пути, как они записаны в кривых.
static QByteArrayList dataFiles(const TMC_GR_DOC &doc)
{
    QByteArrayList files;
    for (int i = 0; i < doc.nGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (g.pcExpr || !g.szFileName || !*g.szFileName)
            continue;
        const QByteArray name(g.szFileName);
        if (!files.contains(name))
            files << name;
    }
    return files;
}

/// @brief Кривые документа и остальные рассчитанные элементы тех же файлов.
///
/// Документ, открытый прямо из `.s`, показывает один S11: S21 нужно взять из файла.
/// @param[in] doc  графики документа
/// @return Сначала кривые документа, затем элементы с `extra`; не больше 64.
static std::vector<MatchCurve> elementCurves(const TMC_GR_DOC &doc)
{
    std::vector<MatchCurve> curves = matchCurves(doc);
    const QByteArrayList files = dataFiles(doc);
    constexpr int kMost = 64;
    int count = 0;
    for (int k = 0; k < files.size(); ++k) {
        const TmcMatrixFile f = TmcReadMatrixFile(files[k].constData());
        const int dim = int(f.ports.size());
        // По столбцам: S21 — раньше S12, как и считают, возбуждая сначала вход 1.
        for (int m = 0; m < dim * dim && count < kMost; ++m) {
            const int n = (m % dim) * dim + m / dim;
            const std::pair<int, int> to = f.ports[size_t(n / dim)], from = f.ports[size_t(n % dim)];
            const bool calculated = std::any_of(f.s.begin(), f.s.end(), [n](const auto &s) { return std::isfinite(s[size_t(n)].real()); });
            bool shown = false;
            for (int i = 0; i < doc.nGraph; ++i) {
                const TMC_GR_DOC1 &g = doc.psGraph[i];
                shown = shown || (g.OutFlag && !g.pcExpr && g.szFileName && files[k] == g.szFileName && g.nInp1 == to.first && g.nMod1 == to.second
                                  && g.nInp2 == from.first && g.nMod2 == from.second);
            }
            if (!calculated || shown)
                continue;
            MatchCurve c;
            c.extra = true;
            c.id = 100000 + 10000 * k + n;
            const auto port = [](std::pair<int, int> p) { return QString::number(p.first) + (p.second > 1 ? QStringLiteral("(%1)").arg(p.second) : QString()); };
            const bool plain = to.first < 10 && from.first < 10 && to.second == 1 && from.second == 1;
            c.name = QStringLiteral("S") + port(to) + (plain ? QString() : QStringLiteral(",")) + port(from) + QLatin1Char(' ')
                     + QFileInfo(QString::fromLocal8Bit(files[k])).completeBaseName();
            c.color = seriesColor(count++);
            c.reflection = to == from;
            c.input = from.first;
            c.mode = from.second;
            for (size_t j = 0; j < f.freq.size(); ++j) {
                c.freq.push_back(f.freq[j] * 1e-9);
                c.s.push_back(f.s[j][size_t(n)]);
            }
            curves.push_back(c);
        }
    }
    return curves;
}

/// @brief Ширина входа из заголовка файла `.t` того же расчёта, мм; 0 — файла или такого входа нет.
/// @param[in] smatrix  путь к файлу `.s`
/// @param[in] input    номер входа, с 1
static double inputWidth(const QString &smatrix, int input)
{
    const QFileInfo s(smatrix);
    QFile f(s.dir().filePath(s.completeBaseName() + QStringLiteral(".t")));
    if (!f.open(QIODevice::ReadOnly))
        return 0;
    // Ширины стоят в заголовке: файл в десятки мегабайт целиком не нужен.
    const QByteArray head = f.read(65536);
    const tmcsens::Ports p = tmcsens::readPorts(head.constData(), size_t(head.size()));
    return input >= 1 && input <= int(p.port.size()) ? p.port[size_t(input - 1)].width * 1000 : 0;
}

/// @brief Кривые отражения документа и его файлов.
/// @param[in] doc  графики документа
static std::vector<FaultCurve> faultCurves(const TMC_GR_DOC &doc)
{
    std::vector<FaultCurve> out;
    const QByteArrayList files = dataFiles(doc);
    for (MatchCurve &c : elementCurves(doc)) {
        if (!c.reflection)
            continue;
        const QByteArray file = c.extra ? files.value((c.id - 100000) / 10000) : QByteArray(doc.psGraph[c.id].szFileName);
        FaultCurve f;
        f.width = inputWidth(QString::fromLocal8Bit(file), c.input);
        f.curve = std::move(c);
        out.push_back(std::move(f));
    }
    return out;
}

void MainWindow::showFault()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    FaultSettings settings;
    settings.scale = app->GetProfileInt("Settings", "FaultScale", settings.scale);
    settings.smooth = app->GetProfileInt("Settings", "FaultSmooth", 1) == 1;
    settings.width = atof(app->GetProfileString("Settings", "FaultWidth", "0"));
    settings.eps = atof(app->GetProfileString("Settings", "FaultEps", "1"));
    const auto save = [app](const FaultSettings &s) {
        app->WriteProfileInt("Settings", "FaultScale", s.scale);
        app->WriteProfileInt("Settings", "FaultSmooth", s.smooth ? 1 : 0);
        app->WriteProfileString("Settings", "FaultWidth", QByteArray::number(s.width, 'g', 10).constData());
        app->WriteProfileString("Settings", "FaultEps", QByteArray::number(s.eps, 'g', 10).constData());
    };
    (new FaultWindow([d]() { return faultCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); }, settings, save, this))->show();
}

/// @brief Читает настройки окон элементов S.
static ElementSettings elementSettings()
{
    CWinApp *app = AfxGetApp();
    ElementSettings s;
    s.decibels = app->GetProfileInt("Settings", "PolarElementDb", 0) == 1;
    s.range = atof(app->GetProfileString("Settings", "PolarElementRange", "40"));
    s.magnitude = app->GetProfileInt("Settings", "TwoAxesMagnitude", 0);
    s.phase = app->GetProfileInt("Settings", "TwoAxesPhase", 0);
    s.logX = app->GetProfileInt("Settings", "TwoAxesLog", 0) == 1;
    return s;
}

void MainWindow::showPolarElements()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    const auto save = [](const ElementSettings &s) {
        AfxGetApp()->WriteProfileInt("Settings", "PolarElementDb", s.decibels);
        AfxGetApp()->WriteProfileString("Settings", "PolarElementRange", QByteArray::number(s.range).constData());
    };
    (new PolarElementWindow([d]() { return elementCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                            elementSettings(), save, this))->show();
}

void MainWindow::showTwoAxes()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    const auto save = [](const ElementSettings &s) {
        AfxGetApp()->WriteProfileInt("Settings", "TwoAxesMagnitude", s.magnitude);
        AfxGetApp()->WriteProfileInt("Settings", "TwoAxesPhase", s.phase);
        AfxGetApp()->WriteProfileInt("Settings", "TwoAxesLog", s.logX);
    };
    (new TwoAxesWindow([d]() { return elementCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                       elementSettings(), save, this))->show();
}

/// @brief Читает матрицы S одного файла.
/// @param[in] path  путь к `.s`
/// @return Файл; без частот — формат другой или данных нет.
static NetworkFile networkFile(const QString &path)
{
    TmcMatrixFile f = TmcReadMatrixFile(path.toLocal8Bit().constData());
    NetworkFile n;
    n.path = path;
    n.name = QFileInfo(path).fileName();
    for (const auto &[input, mode] : f.ports)
        n.ports << QString::number(input) + (mode > 1 ? tmci18n::tr(" (мода %1)", " (mode %1)").arg(mode) : QString());
    for (const double v : f.freq)
        n.freq.push_back(v * 1e-9);
    n.s = std::move(f.s);
    return n;
}

/// @brief Читает матрицы S всех файлов документа.
/// @param[in] doc  графики документа
/// @return Файлы, в которых есть данные.
static std::vector<NetworkFile> networkFiles(const TMC_GR_DOC &doc)
{
    std::vector<NetworkFile> out;
    for (const QByteArray &name : dataFiles(doc)) {
        NetworkFile n = networkFile(QString::fromLocal8Bit(name));
        if (!n.freq.empty())
            out.push_back(std::move(n));
    }
    return out;
}

/// @brief Файлы семейства: из документа и остальные варианты тех же заданий рядом с ними.
/// @param[in] doc  графики документа
static std::vector<FamilyFile> familyFiles(const TMC_GR_DOC &doc)
{
    std::vector<FamilyFile> out;
    QSet<QString> seen;
    const auto add = [&](NetworkFile &&n) {
        if (n.freq.empty() || seen.contains(QFileInfo(n.path).absoluteFilePath().toLower()))
            return;
        seen << QFileInfo(n.path).absoluteFilePath().toLower();
        const TaskInfo t = taskInfo(n.path);
        out.push_back({std::move(n), t});
    };
    for (NetworkFile &n : networkFiles(doc)) {
        const QString path = n.path;
        add(std::move(n));
        for (const QString &other : seriesFiles(path))
            add(networkFile(other));
    }
    return out;
}

void MainWindow::showNetwork()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    NetworkSettings settings;
    settings.view = app->GetProfileInt("Settings", "NetworkView", settings.view);
    settings.part = app->GetProfileInt("Settings", "NetworkPart", settings.part);
    settings.z0 = atof(app->GetProfileString("Settings", "NetworkZ0", "0"));
    const auto save = [app](const NetworkSettings &s) {
        app->WriteProfileInt("Settings", "NetworkView", s.view);
        app->WriteProfileInt("Settings", "NetworkPart", s.part);
        app->WriteProfileString("Settings", "NetworkZ0", QByteArray::number(s.z0, 'g', 10).constData());
    };
    (new NetworkWindow([d]() { return networkFiles(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                       settings, save, this))->show();
}

void MainWindow::showReference()
{
    if (TmcDocumentWindow *d = activeDocument())
        (new ReferenceWindow([d]() { return networkFiles(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                             AfxGetApp()->GetProfileInt("Settings", "ReferenceView", REFERENCE_VIEW_DB),
                             [](int v) { AfxGetApp()->WriteProfileInt("Settings", "ReferenceView", v); }, this))->show();
}

void MainWindow::showFamily()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    FamilySettings settings;
    settings.view = AfxGetApp()->GetProfileInt("Settings", "FamilyView", settings.view);
    settings.quantity = AfxGetApp()->GetProfileInt("Settings", "FamilyQuantity", settings.quantity);
    const auto save = [](const FamilySettings &s) {
        AfxGetApp()->WriteProfileInt("Settings", "FamilyView", s.view);
        AfxGetApp()->WriteProfileInt("Settings", "FamilyQuantity", s.quantity);
    };
    (new FamilyWindow([d]() { return familyFiles(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); }, settings, save, this))->show();
}

void MainWindow::showBalance()
{
    if (TmcDocumentWindow *d = activeDocument())
        (new BalanceWindow([d]() { return networkFiles(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); }, this))->show();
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

void MainWindow::onStatusText(int pane, const QString &text)
{
    if (pane <= 0)
        m_statusMain->setText(text);
    else {
        // После «; » вид добавляет замечание к величине Y — оно переводится отдельно.
        const int cut = int(text.indexOf(QLatin1String("; ")));
        m_statusExtra->setText(cut < 0 ? text : text.left(cut + 2) + tmci18n::translate(text.mid(cut + 2)));
    }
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

    // Печать идёт тем же кодом вида, что рисует на экране: контекст рисования
    // подключается к принтеру, разрешение подставляется его собственное.
    case ID_FILE_PRINT:
        if (TmcDocumentWindow *d = activeDocument())
            tmcprint::printView(this, d->view,
                                QString::fromLocal8Bit(d->doc->GetTitle()));
        break;
    case ID_FILE_PRINT_PREVIEW:
        if (TmcDocumentWindow *d = activeDocument())
            tmcprint::previewView(this, d->view,
                                  QString::fromLocal8Bit(d->doc->GetTitle()));
        break;
    case ID_FILE_PRINT_SETUP:
        tmcprint::pageSetup(this);
        break;
    default:
        // Команда есть в меню, но обработчика нет — как в MFC, где пункт
        // остаётся недоступным. Молчим, чтобы не пугать пользователя.
        break;
    }
}

void MainWindow::onNewDocument()
{
    // Как в MFC: документ создаётся без пути, с заголовком «<тип><номер>».
    // Файл для него заводит сам код документа при первом обращении — эта
    // последовательность взята из Windows-версии и не меняется.
    static int counter = 0;
    const QString title = QStringLiteral("%1%2")
                              .arg(QStringLiteral("TMCGROUT"))
                              .arg(++counter);
    createDocumentWindow(QString(), title);
}

void MainWindow::onOpenDocument()
{
    // Фильтр — из строковой таблицы Windows-версии (IDR_TMCGROTYPE):
    // "*.soc;*.$oc;*.s;*.s2p;*.s4p;*.s6p;*.s8p;*.tab". Второй пункт
    // «все файлы» MFC добавляла сама.
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open"), QString(),
        QStringLiteral("TMCGRO (*.soc *.$oc *.s *.s2p *.s4p *.s6p *.s8p *.tab);;All Files (*.*)"));
    if (!path.isEmpty())
        openDocument(path);
}

void MainWindow::openDocument(const QString &path)
{
    // Как в MFC (CDocument::OnOpenDocument): файла нет — сообщение, документ не
    // создаётся. Раньше открывалось пустое окно и рядом появлялся служебный
    // файл (Т-29). Путь с буквами вне кодовой страницы Windows код документа
    // открыл бы не тот (café -> cafe, Т-20) — тоже не открываем.
    if (!QFileInfo(path).isFile()) {
        QMessageBox::warning(this, windowTitle(),
            tmci18n::tr("Файл не найден:\n%1", "File not found:\n%1").arg(QDir::toNativeSeparators(path)));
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
    createDocumentWindow(path, QFileInfo(path).fileName());
}

void MainWindow::createDocumentWindow(const QString &path, const QString &title)
{
    TmcDocumentWindow *d = new TmcDocumentWindow;
    d->doc = CTMCGROUTDoc::TmcCreate();
    if (!path.isEmpty())
        d->doc->SetPathName(path.toLocal8Bit().constData());
    d->doc->SetTitle(title.toLocal8Bit().constData());

    d->view = CTMCGROUTView::TmcCreate();
    d->view->m_pDocument = d->doc;

    d->widget = new MfcViewWidget(this);
    d->widget->setView(d->view);
    CTMCGROUTView *v = d->view;
    new AutoFitScroll(d->widget, [v]() { const CSize s = v->FitSize(); return QSize(s.cx, s.cy); }, [v]() {
        const CSize total = v->GetTotalSize();
        v->SetScrollSizes(MM_HIMETRIC, total, CSize(total.cx / 2, total.cy / 2), CSize(total.cx / 50, total.cy / 50));
    });
    connect(d->widget, &MfcViewWidget::statusTextChanged, this, &MainWindow::onStatusText);
    d->markers = new GraphMarkers(d->widget, &v->markers, [v]() {
        MarkerGraph g = tmcMarkerGraph(v, false);
        // Отсчёты называются так же, как ось: у фазы подпись зависит от вида.
        g.yName = tmcAxisName(v->AxisYName());
        return g;
    });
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

    // Строку состояния наполняет код Windows-версии (PutTrace/PutStatistics)
    // через рамку окна. Направляем её в виджет этого документа до первого
    // обновления вида: правая ячейка заполняется уже при подготовке графиков.
    m_frame->m_wndStatusBar.SetHost(d->widget);

    // Вид читает документ и готовит графики — тот же порядок, что в MFC.
    d->widget->initialUpdate();

    // Документ хранит только имена файлов: пока задание не посчитано, график пуст — надпись говорит почему.
    new MissingNote(d->widget->viewport(), path, [d]() { return tmcMissingData(d->doc->grdoc); },
                    [this](const QString &other) { openDocument(other); }, [v, d]() { return tmcPlotRect(v, d->widget); });
    // Щелчок по ошибке в подписи кривой открывает пояснение.
    new CurveErrors(d->widget, [v]() {
        return TmcMarkerAccess::Faults(v, [](const auto &g) {
            return tmci18n::tr("элемент S, порт и тип волны %1 %2 — %3 %4", "S element, port and mode %1 %2 - %3 %4").arg(g.nInp1).arg(g.nMod1).arg(g.nInp2).arg(g.nMod2);
        });
    });

    m_documents.append(d);
    if (m_recent && !path.isEmpty())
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
    tmcabout::show(this, QStringLiteral("About TMCGROUT"),
                   QStringLiteral("TMCGROUT"),
                   QStringLiteral("Просмотр выходных характеристик "
                                  "S-матриц пакета TMC Suite."));
}

void MainWindow::onSubWindowActivated(QMdiSubWindow *)
{
    // Строка состояния показывает данные того документа, окно которого активно.
    TmcDocumentWindow *d = activeDocument();
    m_frame->m_wndStatusBar.SetHost(d ? d->widget : nullptr);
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
