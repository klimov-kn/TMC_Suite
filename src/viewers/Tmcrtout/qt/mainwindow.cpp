/// @file mainwindow.cpp
/// @brief Главное окно TMCROS: таблицы меню и панели, открытие документов, передача команд виду, печать.
///
/// Часть модуля «Вьювер TMCROS». Описание методов — в `mainwindow.h`.
/// @see https://www.tamic.ru/docs/code/tmcros.html#commands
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
#include <QToolBar>

#include "filedrop.h"
#include "mfcviewwidget.h"
#include "welcomepanel.h"
#include "printsupport.h"
#include "recentfiles.h"
#include "pathcheck.h"
#include <QDateTime>
#include <QDir>
#include "commandupdate.h"
#include "theme.h"
#include "i18n/tmci18n.h"
#include "mousewatchdog.h"
#include "windowplacement.h"
#include "curvewindow.h"
#include "autofit.h"
#include "liverefresh.h"
#include "missingnote.h"
#include "viewpicture.h"
#include "viewportpanel.h"
#include "spectrogramwindow.h"
#include "arcwindow.h"
#include "pulsewindow.h"
#include "sensorwindow.h"
#include "spectrumwindow.h"
#include "tdrwindow.h"

// Классы, перенесённые из Windows-версии: документ, вид и рамка окна.
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "MainFrm.h"
#include "TmcSignalPhase.h"
#include "docstamp.h"
#include "markerlink.h"
#include "resource.h"

// Д-8: способ разворота фазы в графиках-выражениях (tmcgrexpression.cpp Windows-версии):
// 0 — фаза монотонно убывает (по умолчанию, как было), 1 — стандартный разворот с порогом π.
/// Способ разворота фазы кривых-выражений (определён в `tmcgrexpression.cpp`); меняет флажок меню Config.
/// Он же включает непрерывную фазу сигнала на графике «Phase» (`TmcSignalPhase.h`).
extern int g_nTmcPhaseUnwrap;

// Разметка диалогов из dialogs/dialog_registry.cpp (порождён rc2ui):
// заполняет таблицы слоя совместимости — «диалог -> разметка» и
// «номер элемента -> имя».
/// @brief Регистрирует разметку диалогов TMCROS в слое совместимости (определена в `dialogs/dialog_registry.cpp`).
void TmcInstallDialogs_tmcros();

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

/// Меню Edit.
const MenuItem kEditMenu[] = {
    { ID_EDIT_DOCUMENT,           "&Characteristics",      "Ctrl+D" },
    { ID_EDIT_ADDCHARACTERISTICS, "&Add characteristics",  "Ctrl+A" },
    { ID_EDIT_TOSMATRIX,          "&To S-matrix",          "Alt+T" },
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

// Панель инструментов — порядок кнопок и разделителей из секции TOOLBAR.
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

/// Кнопки панели инструментов в порядке секции TOOLBAR ресурса Windows-версии.
const ToolItem kToolBar[] = {
    { ID_FILE_OPEN,                          "ID_FILE_OPEN",                          "Open" },
    { 0, nullptr, nullptr },
    { ID_EDIT_ADDCHARACTERISTICS,            "ID_EDIT_ADDCHARACTERISTICS",            "Add characteristics" },
    { ID_EDIT_DOCUMENT,                      "ID_EDIT_DOCUMENT",                      "Characteristics" },
    { ID_EDIT_TOSMATRIX,                     "ID_EDIT_TOSMATRIX",                     "To S-matrix" },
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
    { ID_APP_ABOUT,                          "ID_APP_ABOUT",                          "About TMCROS" },
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    // Пиктограммы собраны в статическую библиотеку. Компоновщик выбрасывает
    // инициализатор ресурсов, если на него никто не ссылается, поэтому зовём
    // его явно — иначе панель окажется без картинок.
    Q_INIT_RESOURCE(tmcros);

    // Разметка диалогов (dialogs/dialog_registry.cpp, порождён rc2ui).
    // Вызов явный по той же причине, что и Q_INIT_RESOURCE: файл лежит в
    // статической библиотеке, и без ссылки на него компоновщик его не подключит —
    // диалоги остались бы без разметки.
    TmcInstallDialogs_tmcros();

    // Заголовок — как в ресурсах Windows-версии (строка IDR_MAINFRAME).
    // Имя открытого документа Qt добавит сам, когда дочернее окно развёрнуто.
    setWindowTitle(QStringLiteral("Tamic Rt Output Signal Viewer"));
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
    drop.suffixes = {QStringLiteral("toc"), QStringLiteral("$oc"), QStringLiteral("t"), QStringLiteral("tos"), QStringLiteral("$os")};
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
    help->addAction(makeAction(ID_APP_ABOUT, QStringLiteral("&About TMCROS...")));
}

void MainWindow::createViewportPanel()
{
    m_viewport = new ViewportPanel(this);
    connect(m_viewport, &ViewportPanel::reported, this, [this](const QString &text) { onStatusText(0, text); });
    m_viewport->setGraphKinds({{"Сигнал от времени", "Signal against time", "IDC_GRPAR_YSKSV1"},
                               {"Амплитуда от времени", "Amplitude against time", "IDC_GREDIT_SFILENAME2"},
                               {"Фаза от времени, градусы", "Phase against time, degrees", "IDC_GREDIT_SFILENAME3"},
                               {"Фаза от времени, радианы", "Phase against time, radians", "IDC_GREDIT_SFILENAME5"},
                               {"КСВ от времени", "VSWR against time", "IDC_GREDIT_SFILENAME4"},
                               {"Ослабление L = −20·lg A от времени, дБ", "Attenuation L = -20 lg A against time, dB", "IDC_GREDIT_SFILENAME6"}});
    m_viewport->addChart(QStringLiteral("Signal spectrum (FFT)..."), "actionSpectrum", [this]() { showSpectrum(); });
    m_viewport->addChart(QStringLiteral("Spectrogram (time - frequency)..."), "actionSpectrogram", [this]() { showSpectrogram(); });
    m_viewport->addChart(QStringLiteral("Resonances from ringing..."), "actionResonances", [this]() { showResonances(); });
    m_viewport->addChart(QStringLiteral("Reflections along the length, time gate..."), "actionReflections", [this]() { showReflections(); });
    m_viewport->addChart(QStringLiteral("Phase difference of two curves..."), "actionPhaseDifference", [this]() { showPhaseDifference(); });
    m_viewport->addChart(QStringLiteral("Field sensors (E, H, S)..."), "actionSensors", [this]() { showSensors(); });
    m_viewport->addChart(QStringLiteral("Pulse at the sensor (time and spectrum)..."), "actionSensorPulse", [this]() { showSensorPulse(); });
    m_viewport->addChart(QStringLiteral("Sensor arc (angle - time)..."), "actionSensorArc", [this]() { showSensorArc(); });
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

/// @brief Собирает фазы показываемых кривых документа: абсцисса — время, нс; фаза — градусы.
/// @param[in] doc  графики документа
/// @return Кривые с данными в порядке документа; имя — подпись или номер кривой.
static std::vector<PhaseCurve> phaseCurves(const TMC_GR_DOC &doc)
{
    std::vector<PhaseCurve> curves;
    for (int i = 0; i < doc.nGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (!g.OutFlag || g.nPoint <= 0 || !g.pFreq || !g.pSmatr)
            continue;
        PhaseCurve c;
        c.name = tmcCurveName(doc, i);
        for (int j = 0; j < g.nPoint; ++j)
            c.x.push_back(g.pFreq[j] * 1e9);
        c.phase = TmcSignalPhaseCurve(g);
        c.freq = g.dFreq;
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
    (new PhaseDifferenceWindow(source, stamp, []() { return tmci18n::tr("Время, нс", "Time, ns"); },
         []() { return tmci18n::tr("Фаза A минус фаза B, знак — как на графике фазы TMCROS. Плюс: сигнал A запаздывает.",
                     "Phase of A minus phase of B, signed as on the TMCROS phase graph. Positive: signal A lags."); },
         this))->show();
}

/// @brief Собирает сигналы документа для окна спектра.
/// @param[in] doc  графики документа
/// @return Показываемые кривые с данными; имя — подпись или номер кривой.
static std::vector<SignalCurve> signalCurves(const TMC_GR_DOC &doc)
{
    std::vector<SignalCurve> curves;
    for (int i = 0; i < doc.nGraph; ++i) {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        if (!g.OutFlag || g.nPoint <= 0 || !g.pFreq || !g.pSmatr)
            continue;
        SignalCurve c;
        c.id = i;
        c.name = tmcCurveName(doc, i);
        c.color = TmcPenColor(COLORREF(g.LineColor));
        c.t.assign(g.pFreq, g.pFreq + g.nPoint);
        for (int j = 0; j < g.nPoint; ++j)
            c.u.push_back(double(g.pSmatr[j].x));
        curves.push_back(c);
    }
    return curves;
}

void MainWindow::showSpectrum()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    SpectrumSettings settings;
    settings.view = app->GetProfileInt("Settings", "SpectrumView", settings.view);
    settings.taper = app->GetProfileInt("Settings", "SpectrumTaper", settings.taper);
    settings.level = atof(app->GetProfileString("Settings", "SpectrumLevel", "-3"));
    settings.threshold = atof(app->GetProfileString("Settings", "SpectrumThreshold", "-40"));
    const auto save = [app](const SpectrumSettings &s) {
        app->WriteProfileInt("Settings", "SpectrumView", s.view);
        app->WriteProfileInt("Settings", "SpectrumTaper", s.taper);
        app->WriteProfileString("Settings", "SpectrumLevel", QByteArray::number(s.level).constData());
        app->WriteProfileString("Settings", "SpectrumThreshold", QByteArray::number(s.threshold).constData());
    };
    const auto interval = [d]() {
        const QList<MarkerReading> m = d->markers->readings(d->markers->graph());
        if (m.size() < 2 || !m[0].valid || !m[1].valid)
            return std::pair(0.0, 0.0);
        return std::pair(std::min(m[0].param, m[1].param), std::max(m[0].param, m[1].param));
    };
    (new SpectrumWindow([d]() { return signalCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                        interval, settings, save, this))->show();
}

/// @brief Участок между маркерами 1 и 2 активного графика документа, с.
/// @param[in] d  окно документа
/// @return Начало и конец; (0, 0) — маркеров нет.
static std::pair<double, double> markerInterval(TmcDocumentWindow *d)
{
    const QList<MarkerReading> m = d->markers->readings(d->markers->graph());
    if (m.size() < 2 || !m[0].valid || !m[1].valid)
        return std::pair(0.0, 0.0);
    return std::pair(std::min(m[0].param, m[1].param), std::max(m[0].param, m[1].param));
}

void MainWindow::showSpectrogram()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    SpectrogramSettings settings;
    settings.taper = app->GetProfileInt("Settings", "SpectrogramTaper", settings.taper);
    settings.overlap = atof(app->GetProfileString("Settings", "SpectrogramOverlap", "75"));
    settings.depth = atof(app->GetProfileString("Settings", "SpectrogramDepth", "60"));
    const auto save = [app](const SpectrogramSettings &s) {
        app->WriteProfileInt("Settings", "SpectrogramTaper", s.taper);
        app->WriteProfileString("Settings", "SpectrogramOverlap", QByteArray::number(s.overlap).constData());
        app->WriteProfileString("Settings", "SpectrogramDepth", QByteArray::number(s.depth).constData());
    };
    (new SpectrogramWindow([d]() { return signalCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                           [d]() { return markerInterval(d); }, settings, save, this))->show();
}

/// @brief Файлы сигналов документа: рядом с ними ядро кладёт файлы датчиков.
/// @param[in] doc  графики документа
/// @return Полные пути без повторов.
static QStringList signalFiles(const TMC_GR_DOC &doc)
{
    QStringList files;
    for (int i = 0; i < doc.nGraph; ++i) {
        const char *name = doc.psGraph[i].szFileName;
        const QString path = name && *name ? QFileInfo(QString::fromLocal8Bit(name)).absoluteFilePath() : QString();
        if (!path.isEmpty() && !files.contains(path, Qt::CaseInsensitive))
            files << path;
    }
    return files;
}

void MainWindow::showSensors()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    SensorSettings settings;
    settings.plot = app->GetProfileInt("Settings", "SensorPlot", settings.plot);
    settings.amplitude = atof(app->GetProfileString("Settings", "SensorInputAmplitude", "0"));
    settings.floor = atof(app->GetProfileString("Settings", "SensorFloor", "-40"));
    const auto save = [app](const SensorSettings &s) {
        app->WriteProfileInt("Settings", "SensorPlot", s.plot);
        app->WriteProfileString("Settings", "SensorInputAmplitude", QByteArray::number(s.amplitude).constData());
        app->WriteProfileString("Settings", "SensorFloor", QByteArray::number(s.floor).constData());
    };
    (new SensorWindow([d]() { return signalFiles(d->doc->grdoc); }, settings, save, this))->show();
}

void MainWindow::showSensorPulse()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    PulseSettings settings;
    settings.plot = app->GetProfileInt("Settings", "SensorPulsePlot", settings.plot);
    settings.input = app->GetProfileInt("Settings", "SensorPulseInput", settings.input) != 0;
    settings.amplitude = atof(app->GetProfileString("Settings", "SensorInputAmplitude", "0"));
    const auto save = [app](const PulseSettings &s) {
        app->WriteProfileInt("Settings", "SensorPulsePlot", s.plot);
        app->WriteProfileInt("Settings", "SensorPulseInput", s.input);
        app->WriteProfileString("Settings", "SensorInputAmplitude", QByteArray::number(s.amplitude).constData());
    };
    (new PulseWindow([d]() { return signalFiles(d->doc->grdoc); }, settings, save, QString(), this))->show();
}

void MainWindow::showSensorArc()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    ArcSettings settings;
    settings.view = app->GetProfileInt("Settings", "SensorArcView", settings.view);
    settings.show = app->GetProfileInt("Settings", "SensorArcShow", settings.show);
    settings.depth = atof(app->GetProfileString("Settings", "SensorArcDepth", "40"));
    settings.marks = app->GetProfileInt("Settings", "SensorArcMarks", 1) != 0;
    settings.amplitude = atof(app->GetProfileString("Settings", "SensorInputAmplitude", "0"));
    const auto save = [app](const ArcSettings &s) {
        app->WriteProfileInt("Settings", "SensorArcView", s.view);
        app->WriteProfileInt("Settings", "SensorArcShow", s.show);
        app->WriteProfileString("Settings", "SensorArcDepth", QByteArray::number(s.depth).constData());
        app->WriteProfileInt("Settings", "SensorArcMarks", s.marks);
        app->WriteProfileString("Settings", "SensorInputAmplitude", QByteArray::number(s.amplitude).constData());
    };
    (new ArcWindow([d]() { return signalFiles(d->doc->grdoc); }, settings, save, this))->show();
}

void MainWindow::showReflections()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    TdrSettings settings;
    settings.view = app->GetProfileInt("Settings", "TdrView", settings.view);
    settings.decibels = app->GetProfileInt("Settings", "TdrDb", settings.decibels) != 0;
    settings.smooth = app->GetProfileInt("Settings", "TdrSmooth", settings.smooth) != 0;
    settings.level = atof(app->GetProfileString("Settings", "TdrLevel", "-20"));
    const auto save = [app](const TdrSettings &s) {
        app->WriteProfileInt("Settings", "TdrView", s.view);
        app->WriteProfileInt("Settings", "TdrDb", s.decibels);
        app->WriteProfileInt("Settings", "TdrSmooth", s.smooth);
        app->WriteProfileString("Settings", "TdrLevel", QByteArray::number(s.level).constData());
    };
    const auto source = [d]() {
        std::vector<TdrFile> out;
        for (const QString &path : signalFiles(d->doc->grdoc)) {
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly))
                continue;
            const QByteArray text = f.readAll();
            out.push_back({QFileInfo(path).fileName(), tmcsens::readPorts(text.constData(), size_t(text.size()))});
        }
        return out;
    };
    const auto stamp = [d]() {
        size_t h = 1;
        for (const QString &path : signalFiles(d->doc->grdoc)) {
            const QFileInfo f(path);
            h = qHashMulti(h, path, f.size(), f.lastModified().toMSecsSinceEpoch());
        }
        return h ? h : 1;
    };
    (new TdrWindow(source, stamp, [d]() { return markerInterval(d); }, settings, save, this))->show();
}

void MainWindow::showResonances()
{
    TmcDocumentWindow *d = activeDocument();
    if (!d)
        return;
    CWinApp *app = AfxGetApp();
    RingSettings settings;
    settings.floor = atof(app->GetProfileString("Settings", "RingFloor", "-40"));
    settings.most = app->GetProfileInt("Settings", "RingCount", settings.most);
    const auto save = [app](const RingSettings &s) {
        app->WriteProfileString("Settings", "RingFloor", QByteArray::number(s.floor).constData());
        app->WriteProfileInt("Settings", "RingCount", s.most);
    };
    (new ResonanceWindow([d]() { return signalCurves(d->doc->grdoc); }, [d]() { return tmcDocStamp(d->doc->grdoc); },
                         [d]() { return markerInterval(d); }, settings, save, this))->show();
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
                              .arg(QStringLiteral("TMCRTOS"))
                              .arg(++counter);
    createDocumentWindow(QString(), title);
}

void MainWindow::onOpenDocument()
{
    // Фильтр — из строковой таблицы Windows-версии (IDR_TMCGROTYPE):
    // "*.toc;*.$oc;*.t". Второй пункт «все файлы» MFC добавляла сама.
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open"), QString(),
        QStringLiteral("TMCRTOS (*.toc *.$oc *.t *.tos *.$os);;All Files (*.*)"));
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
    d->markers = new GraphMarkers(d->widget, &v->markers, [v]() { return tmcMarkerGraph(v, true); });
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
    // через рамку окна — направляем её в виджет этого документа, как в TMCGROUT.
    // Раньше хозяина не было, и эти сообщения пропадали.
    m_frame->m_wndStatusBar.SetHost(d->widget);

    // Вид читает документ и готовит графики — тот же порядок, что в MFC.
    d->widget->initialUpdate();

    // Документ хранит только имена файлов: пока задание не посчитано, график пуст — надпись говорит почему.
    new MissingNote(d->widget->viewport(), path, [d]() { return tmcMissingData(d->doc->grdoc); },
                    [this](const QString &other) { openDocument(other); }, [v, d]() { return tmcPlotRect(v, d->widget); });
    // Щелчок по ошибке в подписи кривой открывает пояснение.
    new CurveErrors(d->widget, [v]() {
        return TmcMarkerAccess::Faults(v, [](const auto &g) {
            return (g.nMod1 == 0 ? tmci18n::tr("порт %1, падающая волна", "port %1, incident wave") : tmci18n::tr("порт %1, рассеянная волна", "port %1, scattered wave")).arg(g.nInp1);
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
    tmcabout::show(this, QStringLiteral("About TMCROS"),
                   QStringLiteral("TMCROS"),
                   QStringLiteral("Просмотр выходных сигналов (временных характеристик) пакета TMC Suite."));
}

void MainWindow::onSubWindowActivated(QMdiSubWindow *)
{
    // Строка состояния показывает данные того документа, окно которого активно.
    TmcDocumentWindow *d = activeDocument();
    if (m_frame)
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
