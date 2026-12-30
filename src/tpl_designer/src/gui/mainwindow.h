/// @file mainwindow.h
/// @brief Мастер задания TPL Designer: пять разделов, холст, проверка, отмена и запись задания.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса. Главное рабочее окно:
/// держит единственный `tpl::Project` в работе, раздаёт указатель на него холсту, панели
/// свойств и странице «Что считать», вызывает ядро генератора (`validate`, `emitMono`,
/// `emitMacro`, `emitChunks`, `readTplFile`, `writeTask`, `ramEstimate`).
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-wizard
#pragma once

#include "fullscreen.h"
#include "geometryview.h"
#include "meshimport.h"
#include "project.h"

#include <QPointer>
#include <QByteArray>
#include <QMap>
#include <QVector>
#include <QWidget>

class FocusWindow;

QT_BEGIN_NAMESPACE
class QAction;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QStackedWidget;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
namespace tpl { struct WriteResult; struct RamEstimate; }
QT_END_NAMESPACE

class MemoryDonut;
class PropertyPanel;
class RunPlanPage;

/// Окно построения задания: дерево разделов слева, страница справа, «Далее» внизу.
///
/// Разделы доступны в любом порядке (как дерево проекта в HFSS), «Далее» просто ведёт
/// по ним по очереди. Состояние живёт в одном tpl::Project — вкладки его не теряют.
///
/// Окно НЕ знает синтаксиса .tpl: весь текст собирает tpl_core.
/// @brief Страница-мастер: дерево разделов «Расчёт · Геометрия · Что считать · Вывод данных · Проверка».
///
/// Создаётся `main.cpp` (заново при смене языка) и лежит в стеке страниц оболочки.
/// Владеет проектом `m_project` и историей отмены (снимки всего проекта); холст
/// `GeometryView`, панель `PropertyPanel` и страница `RunPlanPage` правят проект по
/// указателю и сообщают о правке парами сигналов «перед правкой» (снимок для отмены) и
/// «после правки» (`refreshAll`). Работает в потоке интерфейса.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-wizard
class MainWindow : public QWidget
{
    Q_OBJECT
public:
    /// @brief Строит левую колонку (дерево разделов, «Калькулятор среды», «Вспомогательные
    ///        файлы», «В начало»), пять страниц, список замечаний и кнопки «Назад»/«Далее».
    /// @param[in] parent  родительский виджет; `nullptr` — без родителя.
    explicit MainWindow(QWidget *parent = nullptr);

    /// @brief Заменяет проект в работе, дополняет пустые имена файлов и частоту, сбрасывает историю.
    ///
    /// Пустые имена выходных файлов становятся `signal`, `smatrix`, `pattern`, пустое имя
    /// задания — `task`, пустой список частот — 4 ГГц. Указатель на новый проект получают
    /// холст, панель свойств и страница «Что считать»; холст вписывается в окно.
    /// Зовётся и при переносе задания в новый мастер после смены языка.
    /// @param[in] p  проект (копируется).
    void setProject(const tpl::Project &p);
    /// Задание только на чтение — служебным утилитам и самопроверке.
    /// @return Ссылка на проект в работе; действительна, пока жив мастер.
    const tpl::Project &project() const { return m_project; }

    /// Вставить срез 3D-модели одной правкой (одна отмена). \p box — новая область,
    /// если срез в старую не поместился.
    /// @brief Добавляет фигуры среза 3D-модели в проект одной правкой и выделяет их.
    /// @param[in] res         фигуры среза (`tpl::ImportShapes`); пустой набор — ничего не делает.
    /// @param[in] box         новая счётная область; `std::nullopt` — прежняя.
    /// @param[in] provenance  строка о происхождении (файл, плоскость); дописывается в описание
    ///                        задания, если её там ещё нет.
    void insertImport(const tpl::ImportShapes &res, std::optional<tpl::Box> box,
                      const QString &provenance);

    /// Читает готовый .tpl и раскладывает его по вкладкам мастера.
    ///
    /// Диагностику разбора показывает сам: то, что прочитано не полностью, нельзя
    /// прятать — пользователь должен видеть, что именно программа не поняла, ПРЕЖДЕ
    /// чем начнёт править и сохранять поверх оригинала.
    /// Возвращает false, если файл разобрать не удалось (тогда состояние не тронуто).
    /// @brief Открывает задание `.tpl` (`tpl::readTplFile`) и подхватывает файлы `.eps` блоков `FILE`.
    ///
    /// После чтения показывает сводку (число фигур, портов, частот, вариантов, макро-версия)
    /// и, если есть предупреждения чтения или ошибки проверки, — одно окно `IssueDialog`.
    /// Запоминает папку и имя файла для повторной записи.
    /// @param[in] path  путь к файлу `.tpl`.
    /// @return true — задание прочитано и стало текущим; false — разобрать не удалось (окно с ошибками уже показано).
    bool loadFromFile(const QString &path);

    /// Начать с чистого листа: пустой холст, поля по умолчанию, история забыта.
    /// @brief Ставит новый пустой проект, забывает исходную папку и сопутствующие файлы, открывает раздел 1.
    void resetProject();

    /// Открыть задание из библиотеки образцов как НОВОЕ (без исходной папки).
    /// \p companions — файлы, которые ложатся рядом при каждой записи (готовое
    /// распределение .eps): без них задание сошлось бы на несуществующий файл.
    /// @brief Сбрасывает мастер и открывает задание образца.
    /// @param[in] p           проект, собранный рецептом образца.
    /// @param[in] companions  сопутствующие файлы: имя -> байты (например, `lens.eps`).
    void openSample(const tpl::Project &p, const QMap<QString, QByteArray> &companions);

    /// Есть ли в задании что-то, что жалко потерять (нарисованное или открытый файл).
    /// Нужно, чтобы «Создать» не стёр работу молча.
    /// @return true — в проекте есть фигуры или порты либо задание было открыто из файла.
    bool hasContent() const;
    /// @brief Есть ли в задании правки, которых нет в сохранённом файле.
    ///
    /// Сравниваются файлы, какими они были бы записаны: поправил и вернул обратно — правок нет. Открытый и
    /// не тронутый файл или шаблон — тоже без правок.
    /// @return true — при закрытии есть что терять.
    bool hasUnsavedChanges() const;
    /// @brief Спрашивает «Сохранить изменения?», если есть что терять, и сохраняет по ответу.
    /// @param[in] parent  окно, над которым показать вопрос
    /// @return true — можно продолжать (сохранено, или решено не сохранять); false — «Отмена» или запись не удалась.
    bool askToSave(QWidget *parent);
    /// @brief Имя задания для заголовков и вопросов.
    /// @return `<имя>.tpl`.
    QString taskTitle() const { return m_project.name + QStringLiteral(".tpl"); }

    /// @brief Всё, что надо перенести в новый мастер при смене языка или оформления.
    struct WorkState {
        tpl::Project project;                 ///< задание
        QString sourceDir, sourceName;        ///< откуда открыто или куда сохранено
        bool ownFile = false;                 ///< файл записан этой программой
        QMap<QString, QByteArray> companions; ///< сопутствующие файлы
        bool unsaved = false;                 ///< есть несохранённые правки
        QVector<tpl::Project> undo, redo;     ///< история правок
        int page = 0;                         ///< открытый раздел
    };
    /// @brief Снимает состояние работы.
    /// @return Состояние для `setWorkState`.
    WorkState workState() const;
    /// @brief Восстанавливает состояние работы в новом мастере.
    /// @param[in] s  состояние от `workState`
    void setWorkState(const WorkState &s);

signals:
    /// Пользователь просит вернуться на стартовый экран.
    void backToStartRequested();

private slots:
    /// @brief Показывает страницу раздела и обновляет заголовок и кнопки «Назад»/«Далее».
    ///
    /// На «Геометрии» вписывает холст и отдаёт ему фокус, на «Что считать» обновляет план,
    /// на «Проверке» — сводку.
    /// @param[in] index  номер раздела, 0...4.
    void onSectionChanged(int index);
    /// @brief Переходит к следующему разделу (кнопка «Далее»).
    void onNext();
    /// @brief Возвращается к предыдущему разделу (кнопка «Назад»).
    void onBack();
    /// @brief Открывает полную форму объекта: `ShapeDialog` для фигуры или `PortDialog` для порта.
    ///
    /// Принятая правка записывается в проект одним шагом отмены. После `PortDialog` при
    /// одной частоте задания частота ставится в `PortDialog::wantedFreq()` (частота
    /// согласования порта с сигналом из файла), и об этом пишется в строке подсказки.
    /// @param[in] id  номер фигуры или порта; меньше 0 — ничего не делает.
    void onEditRequested(int id);
    /// @brief Записывает задание: проверка, выбор папки, вопрос о перезаписи, `tpl::writeTask`, итог.
    ///
    /// При ошибках проверки показывает их и не пишет. Итог перечисляет записанные файлы,
    /// напоминает удалить `.s` перед прогоном, держать `_step.h` рядом, даёт строку запуска
    /// (`kernelRunCommand` с `tpl::runFlags`) или имя пакетного файла конвейера; предлагает вернуться на стартовый экран.
    void onGenerate();
    /// @brief «Рассчитать в ядре»: сохраняет задание, как «Создать файл задания», и запускает расчёт.
    ///
    /// TPL Designer запущен из ядра того же вида — задание уходит этому ядру
    /// (`kernelrun::sendToCaller`); запущен сам или задание для другого ядра — запускается
    /// новое ядро рядом с программой (`kernelrun::startKernel`); конвейер из нескольких
    /// заданий — пакетный файл в окне консоли. Старые `.s` перед расчётом удаляются с
    /// согласия пользователя: ядро их дописывает.
    /// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-run
    void onRunKernel();
    /// Окно «Сложение импульсов».
    void onFocus();
    /// @brief Ядро выбрано в списке: показывает, что изменится в задании, и переводит его.
    /// @see https://www.tamic.ru/docs/code/tpl-designer.html#mode-switch
    void onKernelChosen();
    /// Импорт геометрии срезом 3D-модели. Путь пуст — спросить файл.
    void onImport3D(const QString &path = QString());
    /// @brief Сохраняет задание в «Мои образцы» (`samples::saveUserSample`) с названием и описанием.
    ///
    /// Задание с ошибками проверки не сохраняется.
    void onSaveAsSample();
    /// @brief Переносит поля страниц «Расчёт» и «Вывод данных» в проект и обновляет всё окно.
    ///
    /// Частоты собирает `collectFreqs`, окна снятия подтягивает `followTimeWindow`.
    void pullFromForm();

private:
    /// @brief Строит страницу «Расчёт»: имя, ядро, единицы, область, DELTA, время, частоты, конвейер.
    /// @return Страница в области прокрутки; владелец — стек страниц.
    QWidget *buildSetupPage();
    /// @brief Строит страницу «Геометрия»: палитра инструментов, панель действий, холст,
    ///        строки подсказки и координат, панель свойств и список объектов; связывает их сигналы.
    /// @return Страница; владелец — стек страниц.
    QWidget *buildGeometryPage();
    /// @brief Строит страницу «Что считать» (`RunPlanPage`) в области прокрутки.
    /// @return Страница; владелец — стек страниц.
    QWidget *buildRunPlanPage();
    /// @brief Строит страницу «Вывод данных»: файл сигналов, топология, поля, S-матрица, ДН, замер времени.
    /// @return Страница в области прокрутки; владелец — стек страниц.
    QWidget *buildOutputPage();
    /// @brief Строит страницу «Проверка»: сводка, диаграмма памяти, текст файла, «Создать файл задания»,
    ///        «Сохранить как образец…».
    /// @return Страница; владелец — стек страниц.
    QWidget *buildSummaryPage();
    /// @brief Строит палитру инструментов холста (кнопки с подписями и буквенными клавишами) и кнопку «Импорт из 3D…».
    /// @return Виджет палитры; владелец — страница «Геометрия».
    QWidget *buildToolPalette();

    /// @brief Переносит проект в поля страниц «Расчёт» и «Вывод данных» без обратной записи.
    void pushToForm();
    /// @brief Включает и выключает зависимые поля: частота или диапазон, режим полей,
    ///        окно SMATRIX (у порта с сигналом из файла окно необязательно), поля ДН.
    void updateEnabledStates();
    /// Подтянуть окна снятия S-матрицы и ДН под время счёта.
    /// @brief Согласует окна снятия S-матрицы и ДН со временем счёта (`tpl::fitRecordWindow`).
    ///
    /// Окно ДН, которое ядро не закроет до TIME (`tpl::patternWindowCloses`), подрезается
    /// `tpl::patternWindowSafeEnd`. Окна, выставленные внутри счёта, не трогаются.
    /// @param[in] tOld  время счёта до правки, нс
    /// @param[in] old   окна до правки — по ним видно, какое поле ввёл человек
    void followTimeWindow(double tOld, const tpl::OutputSettings &old);
    /// @brief Обновляет всё, что зависит от проекта: подписи частот и конвейера, память ДН,
    ///        подсказку полей, холст, панель свойств, список объектов, сводку, замечания, отмену.
    void refreshAll();
    /// @brief Перестраивает строки списка объектов (фигуры и порты) по проекту и восстанавливает подсветку.
    void refreshLegend();
    /// @brief Обновляет страницу «Проверка»: диаграмму памяти, текстовую сводку задания и текст файла.
    ///
    /// Текст файла — `tpl::emitMono` или оба файла `tpl::emitMacro`; при ошибках проверки вместо
    /// него просьба исправить ошибки.
    void refreshSummary();
    /// Бублик памяти: ОЗУ этого компьютера, занятое и то, что съест расчёт.
    void updateMemoryChart();
    /// @brief Обновляет строку о памяти видеокарты под диаграммой памяти.
    ///
    /// Перечень карт OpenCL запрашивается один раз в фоне (`tmccompute::enumerateDevices`);
    /// карта — та, что выбрана в окне ядра «Compute» (`Compute.ini`), иначе первая с двойной
    /// точностью. Вывод — по правилу ядра (`tpl::gpuFits`) и порогу маленькой сетки.
    /// @param[in] ram  оценка памяти задания (`tpl::ramEstimate`).
    void updateGpuStatus(const tpl::RamEstimate &ram);
    /// Кнопка «Соединить» доступна, только когда выбрано хотя бы две фигуры,
    /// и все они — линии, дуги или контуры.
    void updateMergeButton();
    /// Подсветить в списке объектов то, что выделено на холсте, НЕ перестраивая список.
    void syncLegendSelection();
    /// Сшить выбранное в списке в одну фигуру.
    void mergeSelectedShapes();
    /// Номера ФИГУР, выделенных в списке объектов (порты отсеиваются).
    /// @return Номера фигур, выделенных в списке объектов, в порядке строк.
    QVector<int> selectedShapeIds() const;
    /// @brief Заполняет список замечаний под страницами итогом `tpl::validate` (повторы схлопнуты).
    void updateDiagnostics();
    /// @brief Собирает список частот из полей страницы «Расчёт».
    /// @return Одна частота или сетка «от» до «до» с шагом (допуск полшага на последнюю точку), ГГц;
    ///         при шаге <= 0 или «до» < «от» — только «от».
    QVector<double> collectFreqs() const;
    /// @brief Находит самый мелкий шаг сетки частот, при котором точек не больше `tpl::kMaxFreqs`.
    /// @return Шаг, ГГц, кратный 0.001; считается тем же циклом, что `collectFreqs`.
    double stepForMaxFreqs() const;

    // --- отмена/возврат: снимок всего задания. Задание маленькое, так надёжнее,
    //     чем описывать каждую правку отдельной командой.
    /// @brief Кладёт копию проекта в историю отмены (не глубже `kUndoDepth`) и очищает историю возврата.
    void snapshot();
    /// @brief Возвращает проект из последнего снимка; текущий уходит в историю возврата.
    void undo();
    /// @brief Повторяет отменённую правку; текущий проект уходит в историю отмены.
    void redo();
    /// @brief Включает кнопки «Отменить» и «Вернуть» по наличию снимков.
    void updateHistoryButtons();
    /// @brief Показывает страницу «Геометрия» во весь экран или возвращает окно.
    void setDrawingFullScreen(bool on);

    /// Проект в работе — единственное состояние задания.
    tpl::Project m_project;
    /// true — идёт `pushToForm`; сигналы полей не записываются в проект.
    bool m_loading = false;

    /// Окно «Сложение импульсов»; пусто — закрыто.
    QPointer<FocusWindow> m_focus;
    /// Откуда открыли файл. Сохранение предлагает эту же папку — иначе «сохранить
    /// туда же» превращается в поиск папки вручную при каждой правке.
    QString m_sourceDir;
    /// Имя файла, из которого читали, без расширения. Нужно, чтобы честно сказать
    /// «перезапишете оригинал», когда имя задания не меняли.
    QString m_sourceName;
    /// @brief Общая часть «Создать файл задания» и «Рассчитать в ядре»: проверка, папка,
    ///        вопрос о перезаписи, запись файлов.
    /// @param[out] dirOut  папка, куда записано задание.
    /// @param[out] result  итог записи (имена файлов, замена символов).
    /// @return false — задание не записано (ошибка проверки, отказ, ошибка записи; сообщение уже показано).
    bool saveTaskFiles(QString *dirOut, tpl::WriteResult *result);
    /// @brief Спрашивает о перезаписи существующего файла (если это включено в настройках).
    /// @param[in] target  путь к .tpl
    /// @return true — можно писать.
    bool mayOverwrite(const QString &target);
    /// @brief Пишет файлы задания и запоминает, куда: недавние файлы, «сохранено».
    /// @param[in]  dir     папка
    /// @param[out] result  итог записи
    /// @return true — записано.
    bool writeTo(const QString &dir, tpl::WriteResult *result);
    /// @brief Сохраняет задание как есть, в том числе незаконченное: чтобы продолжить позже.
    /// @return true — записано.
    bool saveAsIs();
    /// @brief Считает нынешнее задание сохранённым.
    void markSaved();
    /// @brief Дочитывает поля, где число ещё не закончили набирать.
    void finishTyping();
    /// @brief Отпечаток задания, каким оно сейчас сохранено (или открыто).
    QByteArray m_savedPrint;
    /// @brief Файл `m_sourceName` записан этой программой: повторная запись не теряет чужого текста.
    bool m_ownFile = false;
    /// @brief Показывает под кнопками строку о запуске расчёта.
    /// @param[in] text  текст; пусто — строка скрыта.
    void setRunNote(const QString &text);

    /// Сопутствующие файлы задания (имя -> байты): пишутся рядом с .tpl.
    QMap<QString, QByteArray> m_companions;

    /// Снимки проекта для отмены, последний — самый свежий.
    /// Ядро, для которого начерчено задание: по нему видно, что в списке выбрали другое.
    tpl::Kernel m_drawnFor = tpl::Kernel::H;
    QVector<tpl::Project> m_undo;
    /// Снимки проекта для возврата отменённого.
    QVector<tpl::Project> m_redo;

    /// Дерево разделов слева; данные строки — номер раздела.
    QTreeWidget *m_tree = nullptr;
    /// Стек пяти страниц разделов.
    QStackedWidget *m_stack = nullptr;
    /// Кнопка «Назад».
    QPushButton *m_back = nullptr;
    /// Кнопка «Далее».
    QPushButton *m_next = nullptr;
    /// Заголовок текущего раздела.
    QLabel *m_stepLabel = nullptr;
    /// Список замечаний проверки под страницами (виден во всех разделах).
    QListWidget *m_diag = nullptr;

    // --- страница «Расчёт» ---
    /// Имя файла задания без расширения (`Project::name`).
    QLineEdit *m_name = nullptr;
    /// Ядро расчёта: H или X (`Project::kernel`).
    QComboBox *m_kernel = nullptr;
    /// Единицы на линейке холста (`Project::unit`); на файл не влияют.
    QComboBox *m_unit = nullptr;
    /// Левая граница области по X, мм.
    QDoubleSpinBox *m_xMin = nullptr;
    /// Правая граница области по X, мм.
    QDoubleSpinBox *m_xMax = nullptr;
    /// Нижняя граница области по Y, мм.
    QDoubleSpinBox *m_yMin = nullptr;
    /// Верхняя граница области по Y, мм.
    QDoubleSpinBox *m_yMax = nullptr;
    /// Шаг сетки DELTA, мм.
    QDoubleSpinBox *m_delta = nullptr;
    /// Время счёта TIME, нс.
    QDoubleSpinBox *m_time = nullptr;
    /// Переключатель «Одна частота».
    QRadioButton *m_freqOne = nullptr;
    /// Переключатель «Диапазон частот».
    QRadioButton *m_freqRange = nullptr;
    /// Единственная частота, ГГц.
    QDoubleSpinBox *m_freqSingle = nullptr;
    /// Начало диапазона частот, ГГц.
    QDoubleSpinBox *m_freqStart = nullptr;
    /// Конец диапазона частот, ГГц.
    QDoubleSpinBox *m_freqEnd = nullptr;
    /// Шаг диапазона частот, ГГц.
    QDoubleSpinBox *m_freqStep = nullptr;
    /// Частоты, которые сейчас выражают поля: изменились — значит, правили именно их.
    QVector<double> m_formFreqs;
    /// Подпись: вид файла по числу частот или выходы из «частот больше 99» (ссылки).
    QLabel *m_freqInfo = nullptr;
    /// Конвейер: одну сетку частот — в несколько файлов задания.
    QCheckBox *m_chunkOn = nullptr;
    /// Частот в одном задании конвейера, 1...99.
    QSpinBox *m_chunkSize = nullptr;
    /// Подпись о разложении по заданиям.
    QLabel *m_chunkInfo = nullptr;

    // --- страница «Геометрия» ---
    /// Холст геометрии.
    GeometryView *m_view = nullptr;
    /// Панель свойств выделенного.
    PropertyPanel *m_panel = nullptr;
    /// Список объектов задания (фигуры, затем порты); данные строки — номер объекта.
    QListWidget *m_legend = nullptr;
    /// Строка выбора шага (`Project::signalSteps`).
    QWidget *m_stepsBar = nullptr;
    /// Шаг, сигналы которого на экране.
    QComboBox *m_steps = nullptr;
    /// Список объектов и холст показывают одно выделение и толкают друг друга.
    /// Флаг разрывает круг: без него Ctrl-клик уходил бы в бесконечную переустановку.
    bool m_syncingSelection = false;
    /// Координаты курсора на холсте, мм.
    QLabel *m_cursor = nullptr;
    /// Строка подсказки под холстом (подсказка инструмента, итоги команд).
    QLabel *m_hint = nullptr;
    /// Кнопки инструментов; нажатая соответствует инструменту холста.
    QVector<QToolButton *> m_tools;
    /// Действие «Отменить».
    QAction *m_undoAct = nullptr;
    /// «Во весь экран» на странице «Геометрия».
    QAction *m_fullAct = nullptr;
    /// Полный экран; создаётся при первом включении.
    QPointer<FullScreen> m_full;
    /// Показанные раньше замечания: в полном экране всплывают только новые.
    QStringList m_seenIssues;
    /// Действие «Вернуть».
    QAction *m_redoAct = nullptr;

    // --- страница «Что считать» ---
    /// Страница «Что считать»: варианты, возбуждения, угловой свип.
    RunPlanPage *m_plan = nullptr;

    // --- страница «Вывод» ---
    /// Имя файла сигналов `.t` без расширения.
    QLineEdit *m_signalFile = nullptr;
    /// Флажок «топология» (`.tt`).
    QCheckBox *m_topology = nullptr;
    /// Флажок записи полей.
    QCheckBox *m_fieldsOn = nullptr;
    /// Поля только на первом шаге.
    QRadioButton *m_fieldsFirst = nullptr;
    /// Поля на всех шагах.
    QRadioButton *m_fieldsAll = nullptr;
    /// Подсказка о цене записи полей.
    QLabel *m_fieldsHint = nullptr;
    /// Флажок записи S-матрицы.
    QCheckBox *m_sMatrix = nullptr;
    /// Имя файла S-матрицы `.s` без расширения.
    QLineEdit *m_sFile = nullptr;
    QCheckBox *m_sWide = nullptr; ///< ограничить окно SMATRIX в многочастотном режиме
    /// Начало окна снятия S-матрицы, нс.
    QDoubleSpinBox *m_sMin = nullptr;
    /// Конец окна снятия S-матрицы, нс.
    QDoubleSpinBox *m_sMax = nullptr;
    /// Флажок диаграммы направленности.
    QCheckBox *m_pattern = nullptr;
    /// Имя файлов ДН без расширения.
    QLineEdit *m_patternFile = nullptr;
    /// Начало окна накопления ДН, нс.
    QDoubleSpinBox *m_pMin = nullptr;
    /// Конец окна накопления ДН, нс.
    QDoubleSpinBox *m_pMax = nullptr;
    /// Сколько памяти займёт расчёт с диаграммой: на многих тонах её съедает накопление.
    QLabel *m_patternInfo = nullptr;
    /// Замер времени расчёта. Меняет строку запуска, а не файл задания.
    QCheckBox *m_timing = nullptr;

    // --- страница «Проверка» ---
    /// Текстовая сводка задания.
    QPlainTextEdit *m_summary = nullptr;
    /// Кольцевая диаграмма памяти.
    MemoryDonut *m_memDonut = nullptr;
    /// Вывод по памяти: поместится, впритык или не поместится.
    QLabel *m_memStatus = nullptr;
    /// Вывод по памяти видеокарты: поместится ли задание в карту, которую выберет ядро.
    QLabel *m_gpuStatus = nullptr;
    /// Перечень видеокарт запрошен (один раз, в фоне: драйвер отвечает до долей секунды).
    bool m_gpuQueried = false;
    /// Перечень получен.
    bool m_gpuReady = false;
    /// Есть карта с двойной точностью — ядро может считать на видеокарте.
    bool m_gpuUsable = false;
    /// Имя карты, которую выберет ядро (`Compute.ini`, иначе первая с двойной точностью).
    QString m_gpuName;
    /// Память этой карты и её наибольший буфер, байт.
    double m_gpuMem = 0.0, m_gpuMaxAlloc = 0.0;
    /// В ядре включён расчёт на видеокарте (`Compute.ini`, UseGpu и пройденная проверка).
    bool m_gpuOn = false;
    /// Таймер опроса памяти раз в 3 с, пока видна страница «Проверка».
    QTimer *m_memTimer = nullptr;
    /// Текст файла задания (предпросмотр).
    QPlainTextEdit *m_preview = nullptr;
    /// Кнопка «Создать файл задания».
    QPushButton *m_generate = nullptr;
    /// Кнопка «Рассчитать в ядре».
    QPushButton *m_runKernel = nullptr;
    /// Строка под кнопками: кому передано задание и где идёт расчёт.
    QLabel *m_runNote = nullptr;
};
