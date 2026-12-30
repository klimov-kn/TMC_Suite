<div align="center">

<img src=".github/images/banner_en.png" alt="TMC Suite — electrodynamic simulation of planar structures" width="100%">

# TMC Suite

**Scientific software package for electrodynamic simulation of planar structures**

C++ · Qt 6 · Windows (64-bit)

**English** · [Русский](#tmc-suite-русская-версия)

</div>

---

## Overview

**TMC Suite** is an authorial scientific software package by **K. N. Klimov** for electrodynamic
computation and visualization of planar structures (H-polarization and X-mode). It computes
scattering matrices, radiation (directional) patterns, time-domain signals and electromagnetic
fields, and provides interactive viewers to explore the results.

The package consists of **7 programs** and **6 libraries** sharing a single source tree. Version 5
is the Qt 6 edition: the interface is new, while the computational code is that of the MFC edition,
so the file formats stay compatible. The last MFC edition is version
[1.3.1](../../releases/tag/v1.3.1), its code is in the [`mfc`](../../tree/mfc) branch.

## Components

### Computational kernels
| Program | Executable | Purpose |
|---|---|---|
| **PlanarRT_H** | `planarrt_h.exe` | Time-domain Rt-network solver, H-polarization |
| **PlanarRT_X** | `planarrt_x.exe` | Time-domain Rt-network solver, X-mode (incl. magnetized plasma) |

### Viewers & tools
| Program | Executable | Purpose |
|---|---|---|
| **TMCGROUT** | `tmcgrout.exe` | Scattering-matrix plots |
| **TMC_DN** | `tmc_dn.exe` | Radiation (directional) patterns |
| **TMCROS** | `tmcros.exe` | Time-domain signals |
| **FieldView** | `fieldview.exe` | Interactive visualization of electromagnetic fields (Qt RHI) |
| **TPL Designer** | `TplDesigner.exe` | Visual editor of `.tpl` tasks, import of STEP, STL and OBJ models |

### Libraries
`SFILE95` · `complex` · `exprint` · `TMCLibError` · `PREPR` · `TMCIndan`

## Screenshots

| Field visualization (FieldView) | Task editor (TPL Designer) |
|---|---|
| ![FieldView](.github/images/fieldview_en.png) | ![TPL Designer](.github/images/tpl_designer_en.png) |

| Scattering matrix (TMCGROUT) | Radiation pattern (TMC_DN) |
|---|---|
| ![TMCGROUT](.github/images/tmcgrout_en.png) | ![TMC_DN](.github/images/tmc_dn_en.png) |

| Signals (TMCROS) | Solver at work (PlanarRT_H, on a video card) |
|---|---|
| ![TMCROS](.github/images/tmcros_en.png) | ![PlanarRT_H](.github/images/planarrt_h_en.png) |

## Installation

Both builds are in [Releases](../../releases). Windows 10 or 11, 64-bit; about 240 MB of disk space.
Nothing else has to be installed: everything the programs need is inside.

**Installer** — `TMC_Suite_5.2_Qt6_Setup.exe`:

1. Run the file. If SmartScreen appears, press **More info**, then **Run anyway**: the installer is
   not signed with a paid certificate.
2. Choose *for all users* (administrator rights, `C:\Program Files\TMC Suite Qt`) or *for me only*
   (no rights needed, `%LOCALAPPDATA%\Programs\TMC Suite Qt`).
3. Follow the wizard. If the package is already installed, the wizard offers to update it.

**Archive, no installation** — `TMC_Suite_5.2_win64.zip`: unpack it to any folder you can write to
and start the programs from there, for example `TplDesigner.exe` or `planarrt_h.exe`. Examples and
manuals in Russian and English are inside.

Step-by-step installation with screenshots:
[www.tamic.ru](https://www.tamic.ru/docs/install/windows-qt6.html).

## Running a calculation from the console

The kernels calculate a task without user actions and report to the console. Give the full path to
the task: its folder is where the included files are looked for and the results are written.

```bat
"C:\Program Files\TMC Suite Qt\planarrt_h.exe" "D:\calc\horn.tpl" /Arb /Time
```

If the package is not installed, unpack the archive and use the path to `planarrt_h.exe` there. In a
batch file the command waits for the end of the calculation; in an interactive `cmd` window start it
with `start /wait "" "...\planarrt_h.exe" "D:\calc\horn.tpl" /Arb`.

![Console output](.github/images/console_en.png)

| Key | What it does |
|---|---|
| `/Arb` | calculate all steps and always close the window at the end |
| `/Ar` | calculate all steps; after an error the window stays open |
| `/Time` | write the calculation time report next to the task |
| `/GPU`, `/GPU:n` | calculate on the video card, or on card number `n` (from 0) |
| `/CPU` | calculate on the processor, even if the video card is switched on in the settings |

| Exit code | Meaning |
|---|---|
| 0 | all steps are calculated |
| 1 | error in the task |
| 2 | error during the calculation (the sweep is calculated to the end) |
| 3 | the calculation was stopped |

`planarrt_x.exe` works in the same way. Details:
[www.tamic.ru](https://www.tamic.ru/docs/user-manual/console-mode.html).

## Video card

The main part of the calculation can run on a video card, up to tens of times faster on large grids.
The numbers do not change: the card gives the same results as the processor, bit for bit.

| Item | Details |
|---|---|
| Video card | any card with **OpenCL 1.2** and **double precision** (`cl_khr_fp64`), with a current driver |
| Memory on the card | about 32 bytes per node for H and 96 bytes per node for X; 16 GB hold about 449 and 149 million nodes |
| How to switch on | **Config → Compute (GPU)**: the window checks the card and estimates the speed-up for your machine |
| From the console | keys `/GPU`, `/GPU:n`, `/CPU` |
| Measured speed-up | ×10–12 on 1 million nodes, up to ×36 on tens of millions (one test machine, RTX 5070 Ti) |
| Stays on the processor | small grids, and grids that do not fit into the card's memory; the time report gives the reason |

Tasks with field output are sped up less: the whole grid is copied from the card.

## Input format

Simulations are described in **`.tpl`** text files (the TAMIC input language): geometry, materials,
sources, frequency sweeps and output requests. TPL Designer creates such files in a visual editor.

## What's new in 5.2

- **Quick start:** the first task in 15 minutes, the first chapter of the manual.
- **Multi-frequency run:** a port is matched at every frequency of the set at once (multiplexer port of K. N. Klimov), so one run equals a series of runs.
- **Ideal absorber** `ABSORBER_IDEAL`: the edge of the domain does not reflect at any angle; in TPL Designer it is one button.
- **TPL Designer:** a waveguide task is converted between the H and X kernels with the same answer; run in the kernel by one button; field sensors, pulse summation.
- **Light and dark themes**, recent files, drag and drop in all the programs.
- **Errors are explained:** a click on the red message opens what happened, how to fix it and the line of the task.
- **Plasma and losses:** density profiles, collisions, sweeps by a parameter, comparison with the exact solution for layers.
- **Faster:** runs on the processor up to two times, with the same numbers bit for bit.
- **Markers** on the graphs of TMCROS, TMCGROUT and TMC_DN: values, differences, the largest and smallest value, a table.
- **The graphs follow the calculation** and fit the window.
- **TMCROS:** signal spectrum and comparison of spectra.
- **TMCGROUT:** Smith chart, resonances, band, quality factor, power balance, matching network, group delay.
- **TMC_DN:** polar pattern, beam width, side lobes, all the frequencies at once.
- **FieldView:** field profile along a line, signal at a point, difference of two calculations, full screen.

Old tasks and documents open as before, single-frequency results are the same. What has to be computed again is listed in [`CHANGELOG.md`](CHANGELOG.md).

## What's new in 5.1

- **Kits from videos** in the TPL Designer sample library: 15 sets of ready tasks (waveguide components, horns, filters,
  an anechoic chamber, ground-penetrating radar, RCS, plasma) with the main results and a script that computes the whole set.
- **Multi-frequency S-matrix** is exact for ports in a dielectric and in plasma as well, not only in a vacuum.
- **`MAGNETIC` walls that touch each other** are computed as one wall. Recompute the tasks with such walls.
- **15 fixed defects** (Nos. 190–194, 196–205) in the kernels, TMCROS, FieldView and TPL Designer — see
  [`CHANGELOG.md`](CHANGELOG.md).

![Kits from videos in TPL Designer](.github/images/tpl_designer_kits_en.png)

## What's new in 5.0

- **New interface on Qt 6** for all programs, with Russian and English languages.
- **FieldView** draws fields through Qt RHI (Direct3D 11 or OpenGL).
- **TPL Designer** is now part of the package.
- **Everything built by one command** with MinGW and CMake.
- Code refactoring (dead code and unused files removed, every file, class and function documented
  with links to the website), a build without errors and warnings.

## Building (Windows)

The package is built with **MinGW 13.1**, **Qt 6.11** and **Open CASCADE Technology** (STEP import in
TPL Designer), using CMake and Ninja:

```sh
OCCT_DIR=<folder with OpenCASCADEConfig.cmake> build/build_win.sh
```

Programs go to `dist/win64/bin`, libraries to `dist/win64/lib`, intermediate files to `build/obj`.
The build completes without errors and without warnings. See [`BUILD_ORDER.md`](BUILD_ORDER.md).

## Other systems

| Repository | What it is |
|---|---|
| **this repository** | Windows, Qt 6, 64 bits |
| [TMC Suite for Linux (graphical)](https://github.com/klimov-kn/TMC_Suite_Linux_GUI) | Linux, all six programs on Qt 6 |
| [TMC Suite for Linux (console)](https://github.com/klimov-kn/TMC_Suite_Linux_Console) | Linux, computation kernels without windows |
| [TMC Suite for macOS](https://github.com/klimov-kn/TMC_Suite_MacOS) | macOS, universal build for Apple Silicon and Intel |

## Documentation

Documentation in Russian and English — user manuals, the `.tpl` language reference, the code
reference and the build guide — is published on the project website
[www.tamic.ru](https://www.tamic.ru). Comments in the source code link to the corresponding pages.

## Author & links

- **Author:** K. N. Klimov
- **Website:** [www.tamic.ru](https://www.tamic.ru)
- Social links are provided on the author's profile.

## License

[Apache License 2.0](LICENSE). See also [`NOTICE`](NOTICE).

---
---

<div align="center">

<img src=".github/images/banner_ru.png" alt="TMC Suite — электродинамическое моделирование планарных структур" width="100%">

# TMC Suite (русская версия)

**Научный пакет для электродинамического моделирования планарных структур**

C++ · Qt 6 · Windows (64 бита)

[English](#tmc-suite) · **Русский**

</div>

## О проекте

**TMC Suite** — авторская научная разработка **К. Н. Климова** для электродинамических расчётов и
визуализации планарных структур (H-поляризация и X-мода). Пакет вычисляет матрицы рассеяния,
диаграммы направленности, временные сигналы и электромагнитные поля, а также предоставляет
интерактивные вьюверы для просмотра результатов.

Пакет состоит из **7 программ** и **6 библиотек** с единым деревом исходников. Версия 5 — издание
на Qt 6: интерфейс новый, а расчётный код — из издания на MFC, поэтому форматы файлов совместимы.
Последнее издание на MFC — версия [1.3.1](../../releases/tag/v1.3.1), её код — в ветке
[`mfc`](../../tree/mfc).

## Состав

### Счётные ядра
| Программа | Исполняемый файл | Назначение |
|---|---|---|
| **PlanarRT_H** | `planarrt_h.exe` | Расчётное ядро (Rt-сети во временной области), H-поляризация |
| **PlanarRT_X** | `planarrt_x.exe` | Расчётное ядро (Rt-сети во временной области), X-мода (в т.ч. замагниченная плазма) |

### Вьюверы и средства
| Программа | Исполняемый файл | Назначение |
|---|---|---|
| **TMCGROUT** | `tmcgrout.exe` | Графики матриц рассеяния |
| **TMC_DN** | `tmc_dn.exe` | Диаграммы направленности |
| **TMCROS** | `tmcros.exe` | Временные сигналы |
| **FieldView** | `fieldview.exe` | Интерактивная визуализация электромагнитных полей (Qt RHI) |
| **TPL Designer** | `TplDesigner.exe` | Визуальный редактор заданий `.tpl`, импорт моделей STEP, STL и OBJ |

### Библиотеки
`SFILE95` · `complex` · `exprint` · `TMCLibError` · `PREPR` · `TMCIndan`

## Скриншоты

| Визуализация полей (FieldView) | Редактор заданий (TPL Designer) |
|---|---|
| ![FieldView](.github/images/fieldview_ru.png) | ![TPL Designer](.github/images/tpl_designer_ru.png) |

| Матрица рассеяния (TMCGROUT) | Диаграмма направленности (TMC_DN) |
|---|---|
| ![TMCGROUT](.github/images/tmcgrout_ru.png) | ![TMC_DN](.github/images/tmc_dn_ru.png) |

| Сигналы (TMCROS) | Счётное ядро за работой (PlanarRT_H, на видеокарте) |
|---|---|
| ![TMCROS](.github/images/tmcros_ru.png) | ![PlanarRT_H](.github/images/planarrt_h_ru.png) |

## Установка

Обе поставки — в разделе [Releases](../../releases). Нужны Windows 10 или 11, 64 бита, и около 240 МБ
на диске. Больше ничего ставить не надо: всё необходимое для работы программ уже внутри.

**Установщик** — `TMC_Suite_5.2_Qt6_Setup.exe`:

1. Запустите файл. Если появится окно SmartScreen, нажмите **Подробнее**, затем **Выполнить в любом
   случае**: установщик не подписан платным сертификатом.
2. Выберите установку *для всех пользователей* (нужны права администратора,
   `C:\Program Files\TMC Suite Qt`) или *только для меня* (права не нужны,
   `%LOCALAPPDATA%\Programs\TMC Suite Qt`).
3. Следуйте шагам мастера. Если пакет уже установлен, мастер предложит обновить его.

**Архив без установки** — `TMC_Suite_5.2_win64.zip`: распакуйте в любую папку, куда можно писать, и
запускайте программы прямо оттуда, например `TplDesigner.exe` или `planarrt_h.exe`. Внутри — примеры и
руководства на русском и английском.

Пошаговая установка со снимками:
[www.tamic.ru](https://www.tamic.ru/docs/install/windows-qt6.html).

## Запуск расчёта из консоли

Ядра считают задание без участия пользователя и сообщают ход расчёта в консоль. Путь к заданию
указывайте полным: в его папке ищутся включаемые файлы и туда пишутся результаты.

```bat
"C:\Program Files\TMC Suite Qt\planarrt_h.exe" "D:\calc\horn.tpl" /Arb /Time
```

Если пакет не установлен, распакуйте архив и укажите путь к `planarrt_h.exe` в нём. В bat-файле команда
ждёт конца расчёта; в окне `cmd` запускайте так:
`start /wait "" "...\planarrt_h.exe" "D:\calc\horn.tpl" /Arb`.

![Вывод в консоль](.github/images/console_ru.png)

| Ключ | Что делает |
|---|---|
| `/Arb` | посчитать все шаги и всегда закрыть окно в конце |
| `/Ar` | посчитать все шаги; при ошибке окно остаётся открытым |
| `/Time` | записать рядом с заданием отчёт о времени расчёта |
| `/GPU`, `/GPU:n` | считать на видеокарте или на карте с номером `n` (с нуля) |
| `/CPU` | считать на процессоре, даже если видеокарта включена в настройках |

| Код завершения | Значение |
|---|---|
| 0 | все шаги посчитаны |
| 1 | ошибка в задании |
| 2 | ошибка во время расчёта (свип считается до конца) |
| 3 | расчёт остановлен |

`planarrt_x.exe` работает так же. Подробнее —
[www.tamic.ru](https://www.tamic.ru/docs/user-manual/console-mode.html).

## Видеокарта

Основная часть расчёта может идти на видеокарте: на больших сетках это ускоряет счёт в десятки раз.
Числа при этом не меняются: видеокарта даёт те же результаты, что и процессор, бит в бит.

| Что | Подробности |
|---|---|
| Видеокарта | любая с **OpenCL 1.2** и **двойной точностью** (`cl_khr_fp64`), со свежим драйвером |
| Память на карте | примерно 32 байта на узел для H и 96 байт на узел для X; в 16 ГБ помещается около 449 и 149 млн узлов |
| Как включить | **Настройки → Расчёт на видеокарте**: окно проверит карту и оценит ускорение на вашей машине |
| Из консоли | ключи `/GPU`, `/GPU:n`, `/CPU` |
| Измеренное ускорение | ×10–12 на 1 млн узлов, до ×36 на десятках миллионов (один проверочный компьютер, RTX 5070 Ti) |
| Остаётся на процессоре | малые сетки и сетки, которые не помещаются в память карты; причину называет отчёт о времени |

Задания с выводом поля ускоряются слабее: с карты копируется вся сетка.

## Формат входных данных

Задачи описываются в текстовых файлах **`.tpl`** (входной язык TAMIC): геометрия, материалы,
источники, частотные развёртки и запросы на вывод. TPL Designer создаёт такие файлы в визуальном
редакторе.

## Что нового в версии 5.2

- **Быстрый старт:** первая задача за 15 минут — первая глава руководства.
- **Многочастотный расчёт:** порт согласован сразу на каждой частоте набора (порт-мультиплексор К. Н. Климова), и один прогон равен серии прогонов.
- **Идеальный поглотитель** `ABSORBER_IDEAL`: край области не отражает волну под любым углом; в TPL Designer это одна кнопка.
- **TPL Designer:** задание с волноводом переводится между ядрами H и X с тем же ответом; расчёт одной кнопкой; датчики поля, сложение импульсов.
- **Светлое и тёмное оформление**, недавние файлы, перетаскивание во всех программах.
- **Ошибки объясняются:** щелчок по красной надписи открывает, что случилось, как исправить и строку задания.
- **Плазма и потери:** профили концентрации, столкновения, серии по параметру, сравнение с точным решением для слоёв.
- **Быстрее:** счёт на процессоре — до двух раз, числа те же бит в бит.
- **Маркеры** на графиках TMCROS, TMCGROUT и TMC_DN: значения, разности, наибольшее и наименьшее значение, таблица.
- **Графики следят за расчётом** и подгоняются под окно.
- **TMCROS:** спектр сигнала и сравнение спектров.
- **TMCGROUT:** диаграмма Смита, резонансы, полоса, добротность, баланс мощности, согласующая цепь, групповая задержка.
- **TMC_DN:** полярная диаграмма, ширина луча, боковые лепестки, все частоты сразу.
- **FieldView:** профиль поля вдоль линии, сигнал в точке, разность двух расчётов, поле во весь экран.

Старые задания и документы открываются как прежде, одночастотные результаты те же. Что нужно пересчитать — в [`CHANGELOG.md`](CHANGELOG.md).

## Что нового в версии 5.1

- **Комплекты из роликов** в библиотеке образцов TPL Designer: 15 наборов готовых заданий (волноводные узлы, рупоры,
  фильтры, безэховая камера, георадар, ЭПР, плазма) с главными результатами и пакетным файлом, который считает весь набор.
- **Многочастотная S-матрица** точна и для портов в диэлектрике и в плазме, а не только в вакууме.
- **Соприкасающиеся стенки `MAGNETIC`** считаются как одна стенка. Задания с такими стенками нужно пересчитать.
- **15 исправленных дефектов** (№ 190–194, 196–205) в ядрах, TMCROS, FieldView и TPL Designer — см.
  [`CHANGELOG.md`](CHANGELOG.md).

![Комплекты из роликов в TPL Designer](.github/images/tpl_designer_kits_ru.png)

## Что нового в версии 5.0

- **Новый интерфейс на Qt 6** во всех программах, русский и английский языки.
- **FieldView** рисует поля через Qt RHI (Direct3D 11 или OpenGL).
- **TPL Designer** вошёл в пакет.
- **Сборка всего пакета одной командой** (MinGW, CMake).
- Рефакторинг кода (удалены мёртвый код и неиспользуемые файлы; описаны все файлы, классы и функции,
  со ссылками на сайт), сборка без ошибок и предупреждений.

## Сборка (Windows)

Пакет собирается **MinGW 13.1**, **Qt 6.11** и **Open CASCADE Technology** (импорт STEP в
TPL Designer) с помощью CMake и Ninja:

```sh
OCCT_DIR=<папка с OpenCASCADEConfig.cmake> build/build_win.sh
```

Программы — в `dist/win64/bin`, библиотеки — в `dist/win64/lib`, промежуточные файлы — в `build/obj`.
Сборка проходит без ошибок и без предупреждений. Подробнее — [`BUILD_ORDER.md`](BUILD_ORDER.md).

## Другие системы

| Репозиторий | Что это |
|---|---|
| **этот репозиторий** | Windows, Qt 6, 64 бита |
| [TMC Suite для Linux (графическая)](https://github.com/klimov-kn/TMC_Suite_Linux_GUI) | Linux, все шесть программ на Qt 6 |
| [TMC Suite для Linux (консольная)](https://github.com/klimov-kn/TMC_Suite_Linux_Console) | Linux, счётные ядра без окон |
| [TMC Suite для macOS](https://github.com/klimov-kn/TMC_Suite_MacOS) | macOS, универсальная сборка для Apple Silicon и Intel |

## Документация

Документация на русском и английском — руководства пользователя, справочник языка `.tpl`,
справочник по коду и инструкция по сборке — опубликована на сайте проекта
[www.tamic.ru](https://www.tamic.ru). Комментарии в исходном коде ссылаются на страницы сайта.

## Автор и ссылки

- **Автор:** К. Н. Климов
- **Сайт:** [www.tamic.ru](https://www.tamic.ru)
- Ссылки на профили — в профиле автора.

## Лицензия

[Apache License 2.0](LICENSE). См. также [`NOTICE`](NOTICE).
