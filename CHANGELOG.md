# История изменений

Все заметные изменения пакета **TMC Suite** фиксируются в этом файле.

Формат основан на [Keep a Changelog](https://keepachangelog.com/ru/1.1.0/),
нумерация версий — по [Semantic Versioning](https://semver.org/lang/ru/).

Дефекты пронумерованы сквозным образом (`#1`, `#2`, …); эти номера используются как
ссылки в документации. Открытые дефекты перечислены в разделе
[Известные ограничения](#известные-ограничения).

---

## [5.2.0] — 2026-12-19

Новые средства просмотра результатов во вьюверах и FieldView, кнопка «Рассчитать в ядре» в TPL Designer. Расчётный код
ядер, формулы и форматы прежних файлов не изменились: результаты те же, что в 5.1. Ядра научились записывать поле в
датчиках (файлы `.sns`), в их окне — связь с TPL Designer и ключ `--run`.

### Добавлено

- **Полярная диаграмма направленности (TMC_DN, дуга датчиков в TMCROS):** 0° — вверху, задние лепестки — внизу. На выбор:
  0° вверху, главный лепесток вверху или 0° справа, как раньше; углы — против часовой стрелки или по часовой. На кольце
  заданного уровня (−3, −10 дБ или любой другой) отмечены все пересечения с диаграммой, у главного лепестка выделена дуга и
  подписана его ширина.
- **Цветовые шкалы во всех окнах со шкалой** (FieldView, спектрограмма, карты «время — угол», «частота — угол», карта серии,
  профиль eps и N в TPL Designer): двойной щелчок по полосе или правая кнопка → «Свойства шкалы…». Готовые шкалы — как в
  HFSS, как в CST, Jet, Viridis, прежние шкалы пакета и другие, для фазы — свои, у которых −180° и +180° одного цвета.
  Можно составить свою шкалу: добавить, сдвинуть, убрать и перекрасить цвета; она видна во всех программах. Настраиваются
  ступени, обратный порядок и пределы. Выбор сразу меняет и полосу, и рисунок и запоминается; прежние шкалы — по умолчанию.
- **Плавный импульс (TPL Designer, окно входа):** задаются амплитуда, длительность от начала до конца и задержка. Импульс
  начинается с нуля, в середине доходит ровно до заданной амплитуды и кончается ровно через заданную длительность. Есть
  без несущей («Файлом сигнала» → «Плавный импульс») и с несущей («Формулой ядра» → «Плавный импульс»).
- **TMCROS, TMCGROUT, TMC_DN:** все новые графики и настройки — в окне «Параметры окна» (правый щелчок внутри осей или
  Ctrl+H), под выбором единиц X и величины Y; в верхнем меню их нет. Кнопка применяет поля окна и открывает график. Там же
  «Сохранить рисунок…» (PNG, JPG, BMP), «Копировать рисунок» и «Копировать данные» (таблица видимых кривых для Excel).
- **TMCGROUT:** вид фазы — исходная, в пределах ±180°, непрерывная, групповая задержка, отклонение от линейной; окно
  разности фаз двух кривых.
- **TMCGROUT:** диаграмма Смита для кривых отражения S11, S22 и т. д.: сетки сопротивлений и проводимостей,
  окружность КСВ, маркеры с отсчётами частоты, модуля, угла, r, x, КСВ и возвратных потерь, печать и копирование. Омы
  показываются после ввода волнового сопротивления входа. Во время расчёта кривая растёт с каждой частотой. Для расчётов
  PlanarRT_X есть флажок, меняющий знак: это ядро записывает отражение поля H, и металл даёт в `.s` +1, а не −1.
- **TMCGROUT:** анализ согласования по любому элементу S: резонансы с частотой, полосой по заданному уровню и
  нагруженной добротностью; Re и Im S; сопротивление z(f); баланс мощности по всей матрице файла; расчёт согласующей цепи
  на выбранной частоте — четвертьволновый трансформатор, короткозамкнутый или разомкнутый шлейф, размеры в долях длины
  волны и в миллиметрах, отражение с этой цепью во всём диапазоне.
- **TMC_DN:** полярная диаграмма в линейном масштабе и в децибелах, несколько кривых сразу; таблица
  лепестков — направление и ширина главного (уровень задаётся, по умолчанию −3 дБ), уровень и направление бокового;
  маркеры «угол – уровень»; копирование и печать.
- **TMC_DN:** «Файл» → «Открыть все частоты…» открывает одним документом все файлы `<имя>_<частота>MHz.DAT`
  многочастотного расчёта. Документ `<имя>_all.dop` создаётся рядом, существующие документы не изменяются.
- **TMC_DN:** «Файл» → «Открыть ЭПР…» — погонная ЭПР объекта по файлам `.t`, без отдельного сценария. Достаточно выбрать
  один файл: остальные углы, частоты и расчёт пустой сцены находятся по именам. Полярная диаграмма, график от угла и от
  частоты, дБ·м или метры, среднее по полосе частот, несколько целей сразу, таблица (наибольшая, ширина лепестка по −3 дБ,
  средняя, наименьшая), маркеры. Окно дополняется, пока ядро считает. Та же команда — в окне «Параметры окна».
- **TMC_DN, геометрия цели на полярной диаграмме ЭПР:** список «Геометрия». Цель читается из задания `.tpl`, лежащего рядом
  с файлами `.t` или папкой выше, и рисуется в центре; кривая отложена в ту сторону, с которой волна падает на цель. Сторона
  входа и направление поворота определяются по заданию.
- **Примеры:** `samples/GRAPHS/07_RCS` — ЭПР металлического конуса и бруска при 72 поворотах, 1,5 … 4 ГГц.
- **TMCGROUT, TMCROS, TMC_DN:** маркеры на графике. Ctrl + щелчок ставит маркер на кривую, перетаскивание и Ctrl + стрелки
  ведут его по ней, правый щелчок убирает. Под подписями кривых — значения и разности с маркером 1, они же печатаются.
  Окно «Маркеры» (Ctrl+M): таблица, поиск наибольшего и наименьшего значения на видимом участке.
- **TMCROS:** спектр сигнала: амплитуда, децибелы, отношение спектров двух сигналов, полоса по заданному
  уровню, окна Ханна и Блэкмана, участок по времени или между маркерами. Между маркерами показывается и 1/Δt.
- **TMCROS:** непрерывная фаза сигнала и окно разности фаз.
- **TMC_DN:** окна «Фазовая диаграмма» и «Фазы излучателей».
- **FieldView:** циклическая шкала фазы ±180° для файлов `.FAZ` — без ложной границы между −180° и +180°; выбор градусов
  или радиан.
- **FieldView:** сине-зелёно-красная шкала: у знакопеременного поля ноль зелёный, у неотрицательного синий. Прежние шкалы
  не изменились.
- **FieldView:** поле во весь экран — F11 (меню «Вид»); выход — F11 или Esc.
- **FieldView:** профиль поля вдоль линии (меню «Вид» → «Поле», Ctrl+L): линию проводят на поле мышью с Ctrl или задают
  координатами; до трёх кривых можно оставить для сравнения. На линиях вдоль осей и под 45° берутся сами узлы сетки.
- **FieldView:** сигнал в точке (меню «Вид» → «Поле», Ctrl+I) — поле в узле от времени по всем тактам, запомненным во время
  расчёта или записанным в серию `.frames`; до трёх точек для сравнения.
- **FieldView:** «Файл» → «Разность с другим расчётом…» — поле одного файла минус поле другого на той же сетке, такты
  подбираются по номеру и времени; наибольшее и среднеквадратичное расхождение — в сведениях о такте. У `.FAZ` берётся
  кратчайшая разность фаз. Работает и во время расчёта; чтобы ядра не пропускали такты, в них включают «Синхронизация».
- **TMCGROUT, TMCROS, TMC_DN:** слежение за расчётом — графики и новые окна обновляются по мере записи результатов.
- **TMCGROUT, TMCROS, TMC_DN:** график вместе с подписями кривых сам подгоняется под размер окна, при печати — под лист;
  двойной щелчок работает по-прежнему. Выключается флажком «Подгонять график под окно» в «Параметрах окна».
- Руководство пользователя (русское и английское): новая глава «Графики вьюверов», разделы FieldView о профиле, сигнале в
  точке и разности расчётов.
- **TPL Designer:** кнопка «Рассчитать в ядре» рядом с «Создать файл задания» — задание сохраняется и сразу считается.
  Открыт из ядра H или X («Файл» → «Новое задание (TPL Designer)», «Правка» → «Правка») — задание считает это же ядро,
  нового окна не появляется; если оно занято другим расчётом, TPL Designer предлагает новое ядро. Запущен сам или задание
  для другого ядра — запускается новое ядро рядом с программой, оно открывает задание и сразу считает; окно после расчёта
  остаётся. Старый `.s` перед расчётом удаляется с согласия пользователя (ядро его дописывает). Конвейер из нескольких
  заданий считает пакетный файл в окне консоли. Из ядра X новое задание начинается с ядра X.
- **TMCROS, «Параметры окна» → «Спектрограмма (время — частота)…»:** картина цветом по одному сигналу: длина кадра
  (авто — восьмая часть участка), перекрытие, окно (без окна, Ханна, Блэкмана), диапазон цвета в дБ относительно единичной
  амплитуды, участок и маркеры, верхняя частота. Резонанс виден горизонтальной гаснущей полосой, дисперсия — наклонной.
- **TMCROS, «Параметры окна» → «Резонансы по звону…»:** частоты, добротности Q = π·f/α, скорость затухания α и время
  спада 1/α по затуханию сигнала после импульса; R² подгонки; «грубо» с нужной длиной участка, если соседний резонанс
  близко. Начало по умолчанию — после максимума сигнала.
- **TPL Designer, проверка задания до запуска:**
  - точность сетки в каждой среде — та же величина, что ядро показывает строкой «Точность» в «Статистике», но для
    диэлектриков, входов и плазмы X-моды, на верхней частоте задания и на краю полосы сигнала из файла. Ошибка длины
    волны больше 1 % — предупреждение с нужным шагом сетки; волна по сетке не идёт — ошибка. Строка «Точность сетки»
    в сводке страницы «Проверка»;
  - стенка у входа: металл или магнитная стенка ближе двух шагов к апертуре любого входа — предупреждение (поле у
    перекрытого входа может расти без предела);
  - память видеокарты: поместится ли задание в карту, выбранную в ядре («Настройки» → «Compute (GPU)»), по тому же
    правилу, по которому ядро уходит на процессор; маленькую сетку ядро считает на процессоре и с картой.
- **Датчики поля** — как зонд временного решателя HFSS: точка, дуга или линия задаётся в задании, ядро записывает поле только
  в ней, графики строит программа просмотра. Величины показаны для единичной падающей волны; поле «Амплитуда входа»
  пересчитывает их на свою.
  - **Ядра H и X:** строки `#OUTPUT` `SENSOR имя; x; y; величины;`, `SENSOR_ARC имя; xc; yc; R; φ1; φ2; dφ;`,
    `SENSOR_LINE имя; x1; y1; x2; y2;`. Файл `<имя задания>_<датчик>.sns` начинается с приходом волны и пишется до конца
    расчёта, поэтому видны и отражения. Расчёт не меняется: `.t` и `.s` с датчиками и без них совпадают бит в бит, на
    процессоре и на видеокарте.
  - **TPL Designer:** датчики рисуются мышью (клавиши S, D, F) и правятся в панели свойств. Вне счётной области, ближе трёх
    шагов сетки к её краю, к металлу или магнитной стенке и на поглотителе датчик не ставится. Если он оказался там позже,
    он показан красным, и задание не записывается.
  - **TMCROS, «Параметры окна» → «Датчики поля (E, H, S)…»:** E, H, вектор Пойнтинга, огибающая, форма импульса рядом со
    входом, мгновенная частота, накопленная энергия, |E|/|H|, направление потока, встречные волны, годограф, спектр,
    передаточная функция «датчик / вход», групповое время, мощность и энергия через линию; отсюда же — спектрограмма и
    резонансы. В таблицах — время прихода, пики E, H и S, длительность, энергия, верность формы, отражения, сравнение датчиков.
  - **TMCROS, «Параметры окна» → «Импульс в датчике (время и спектр)…»** (и «Импульс…» в окне датчиков): сигнал, под ним его
    амплитуда от частоты, вместе со входом или в В/м/ГГц; также дБ, плотность энергии, доля энергии ниже частоты и отношение
    спектров «датчик / вход». В таблице — частота максимума, средняя частота, где лежат 90 % энергии, полосы −3 и −10 дБ.
  - **TMCROS, «Параметры окна» → «Дуга датчиков (угол — время)…»:** поверхность «величина — угол — время» с поворотом
    мышью, цветные картины «угол — время» и «угол — частота», пик и энергия на круговой диаграмме, фазовый центр.
  - **TMC_DN, «Файл» → «Дальний датчик…»** (и в «Параметрах окна»): импульс на любом расстоянии за счётной областью — по
    файлам ДН многочастотного расчёта и сигналу `.t`. Для рупора на 1 м пик отличается от настоящего датчика на 1–4 % при
    углах до 50°. Модель двумерная: поле убывает как 1/√R.
  - **Примеры:** `samples/GRAPHS/08_SENSOR` — рупор излучает импульс: датчики в 0,5 и 1 м, дуга, линия и дальний датчик.
- **Датчики на поле в FieldView:** ядра записывают места датчиков в конец файла топологии (`TOPOLOGY;`), FieldView рисует их
  поверх поля на каждом кадре анимации: точка — значок с именем, дуга — ряд точек, линия — отрезок со стрелкой положительного
  потока. Выключатель — «Топология» → «Датчики поля» (Shift+K), цвет — в параметрах топологии. Без `TOPOLOGY` места берутся
  из файлов `.sns` расчёта. Прежние программы новый файл топологии читают как раньше.
- **Сложение импульсов в точке (TPL Designer, «Геометрия» → «Сложение импульсов…»):** любое число входов с любыми, в том
  числе неравными, промежутками; задержки, при которых импульсы приходят в датчик одновременно и в фазе.
  - Два прохода. «Предварительный расчёт»: каждый вход излучает один, датчик записывает импульс. По записям находятся
    моменты прихода и задержки, сумма показывается до основного расчёта. Учтено всё, что есть в задании: длина рупора,
    дисперсия, диэлектрики, отражения. Есть и задержки по геометрии, и для луча под углом.
  - Сдвигается весь сигнал вместе с несущей: и центр импульса, и Faza. Вес каждого входа задаётся в таблице.
  - Импульс каждого входа виден отдельно, на своей дорожке: форма, пик, время прихода, задержка. Ниже — сумма с задержками и
    без них; время у графиков общее. Способ задержек: без задержек, по геометрии, по расчёту, вручную (ввод в таблице).
  - Окно не закрывает чертёж. Датчик двигают мышью или полями X и Y, и предварительный расчёт повторяется сам; если задержки
    уже применялись, новые применяются тоже.
  - Несколько датчиков: одного предварительного расчёта хватает на все. «Поле для этого датчика» записывает задание
    `<имя>_steps.tpl`, где у каждого датчика свой шаг со своими задержками, и считает шаг выбранного датчика; поле показывает
    FieldView.
  - «Сравнить с расчётом…» кладёт запись датчика основного расчёта поверх предсказанной суммы.
  - **Пример:** `samples/GRAPHS/09_FOCUS` — пять рупоров с неравными промежутками, раскрывы не перекрываются; датчики впереди и
    по сторонам.
- **Ключ ядер `--step=N`:** открыть задание и посчитать только шаг N с выводом топологии и полей и с синхронизацией.
- **FieldView идёт за ядром по шагам задания:** когда ядро начинает следующий шаг, FieldView, который показывает поле прошлого
  шага, сам открывает поле нового с теми же настройками показа. Работает и при расчёте всех шагов подряд, и по кнопкам
  «Пропустить шаг» и «Шаг расчёта». Пройденные шаги остаются открытыми, полная история тактов — у трёх последних.
- **TPL Designer, форма сигнала порта на виду:** график сигнала стоит рядом с полями в свойствах порта и меняется при каждой
  правке; он же есть на странице «Геометрия» у выбранного активного входа, щелчок открывает настройку. На графике деления
  времени и амплитуды, огибающая и центр импульса; показан участок с импульсом, «весь расчёт» — всё время счёта. Если начало
  гауссова импульса обрезано, окно пишет, где должен стоять центр.
- **Карта максимумов поля (FieldView, «Поле» → «Карта максимумов |поля|», Ctrl+M):** наибольшее |поле| каждого узла за все
  такты; видно, где импульсы сложились. Строится и во время счёта, показывает значения у датчиков. Чтобы вошли все такты,
  в ядре включают вывод полей и «Синхронизацию»; если такты пропущены, карта пишет, сколько учтено.
- **TMCROS, TMCGROUT, TMC_DN, настройки графиков в дополнительных окнах:** кнопка «Настройки графика…» и правый щелчок по
  графику — в окнах спектра, спектрограммы, резонансов, датчиков, импульса, дуги, согласования, фаз. Маркеры: Ctrl + щелчок
  ставит, перетаскивание и стрелки ведут, отсчёты и разности (для времени и 1/Δt) — под графиком. Пределы осей X и Y,
  например от 0 до 1; единицы осей (нс — пс, ГГц — МГц, градусы — радианы, доли — проценты и т. д.); логарифмическая ось; цвет
  и видимость каждой кривой; цвета фона, сетки, осей и подписей, толщина линий. Цвета и единицы запоминаются. Картины «угол —
  время», «угол — частота» и спектрограмма увеличиваются колесом мыши.
- **TMC_DN:** «КНД от частоты…» — КНД двумерной задачи на всех частотах открытого расчёта, те же числа, что в подписях
  главного графика; в таблице окна «Диаграмма по частоте» — столбцы КНД в децибелах и в разах.
- **TMCGROUT:** «Расстояние до неоднородности (по S11)…» — на каком расстоянии от входа возникает отражение, по S11 в полосе
  частот: коэффициент отражения, КСВ или возвратные потери. Пики подписаны расстоянием на самой кривой, таблица — расстояние,
  задержка, модуль, КСВ, потери. Дисперсия волновода учтена; ширина входа берётся из файла `.t`, без него окно просит её
  ввести. Под графиком — разрешение и наибольшая дальность. В рефлектограмме TMCROS пики теперь тоже подписаны.
- **TMCGROUT, TMCROS, TMC_DN, имя файла в подписи кривой:** когда в документе кривые разных расчётов, к подписи добавляется имя
  файла — «S21 [insert]», «S21 [empty]»; у одинаковых имён из разных папок — и папка. Так же называются кривые в маркерах,
  таблицах и дополнительных окнах. Правило выбирается в «Параметры окна»: когда файлов несколько, всегда, никогда. Сами
  документы не меняются.
- **Ядра H и X:** ключ `--run` — открыть задание и сразу считать, окно не закрывать (в отличие от `/Ar`).
- **Примеры:** `samples/GRAPHS` в поставке — шесть заданий с готовыми результатами и инструкцией по шагам (RU и EN) для
  графиков вьюверов и средств FieldView.
- **TMCGROUT:** «S21 на полярной диаграмме…» — модуль от центра, фаза по кругу, точки — частоты; линейно или в
  децибелах, маркеры с таблицей. «|S| в дБ и фаза вместе…» — модуль по левой оси Y, фаза (или групповая задержка) по
  правой, по флажку — логарифмическая ось частоты. Элементы, которых нет среди кривых документа, окна берут из файла `.s`.
- **TMCGROUT:** «Z, Y, ABCD, невзаимность…» — матрицы сопротивлений, проводимостей и передачи двух входов (в омах —
  после ввода волнового сопротивления), S21 и S12 с их разностью. S12 и S22 берутся из того же файла или из второго
  файла документа, где возбуждался вход 2; если такого расчёта нет, окно предлагает явное допущение и пишет о нём.
- **TMCROS, TMCGROUT, TMC_DN:** рисунки в векторных SVG и PDF на белом фоне — «Сохранить рисунок…» в «Параметрах окна» и в
  каждом окне графика (поверхность и цветная карта внутри такого файла остаются растром).
- **TMCROS:** «Рефлектограмма и временное окно…» — на каком расстоянии от порта возникают отражения и какие они по
  величине (дисперсия волновода учитывается); окно по времени оставляет только первое отражение или участок между
  маркерами, |S11| и |S21| строятся по всему сигналу и по окну. Пример — `samples/GRAPHS/10_REFLECT`.
- **TMC_DN:** «Карта «частота – угол»…» — диаграммы всех частот одной цветной картой или поверхностью, направление и ширина
  луча по частоте, уровень в выбранном направлении, таблица лепестков по частотам.
- **TPL Designer, «Калькулятор среды»:** eps X-волны, длина волны и число шагов сетки в плазме на рабочей частоте, полоса
  частот с зонами «проходит / не проходит / резонанс», затухание; частота столкновений ν и чем заменить её в задании (N и σ);
  tg δ диэлектрика ↔ проводимость σ. Шаг сетки и полоса берутся из открытого задания.
- **TPL Designer, профиль концентрации:** кнопка «Профиль…» у поля N — линейный, параболический, экспоненциальный, гауссов и
  два слоя Эпштейна вдоль X, Y или от центра, с графиком и критической концентрацией. В задание идёт одна формула, ядро
  считает её в каждом узле. На чертеже N, заданная формулой, видна градиентом, значение — под курсором.
- **TPL Designer, потери:** частота столкновений ν у плазмы и tg δ у диэлектрика (ядро X). На каждой частоте в файл идут
  равносильные N' и σ; исходные ν и tg δ хранятся в шапке задания и возвращаются при открытии.
- При сдвиге фигуры профиль плазмы, заданный формулой, едет вместе с ней (раньше оставался на месте).
- **TMCGROUT, TMCROS, TMC_DN:** в подписи кривой видны данные задания: имя `.tpl`, концентрация N, частота столкновений ν,
  индукция B и шаг сетки DELTA. Задание ищется рядом с файлом результата. В «Параметры окна» выбирается, что показывать:
  только то, что у кривых разное (по умолчанию), всё или ничего.
- **TMCGROUT, TMCROS, TMC_DN:** подписи осей — на языке интерфейса. Исправлены опечатки: `WSVR` → `VSWR`, `mksec` → `usec`,
  `gradus` → `degrees`.
- **TMCGROUT, «Баланс мощности и КПД…»:** отражено, прошло в другие входы, излучено, поглощено и КПД излучения на каждой
  частоте. Излучённая мощность — поток через контур ДН по файлам `.DAT` и `.t` того же расчёта; у рупора без потерь сумма
  сходится до 0,1–0,4 %. Если ДН не считалась, окно говорит, чем является остаток. Если контур ДН касается поглотителя,
  окно предупреждает, что мощности верить нельзя.
- **TMCGROUT, «Сравнение с точным решением…»:** S11 и S21 рядом с точным решением для плоских слоёв поперёк тракта
  (диэлектрик, tg δ, σ, плазма с профилем N, столкновения, поле B). Слои берутся из задания `.tpl` или вводятся в таблицу; ниже —
  наибольшее и среднеквадратичное отличие.
- **TPL Designer, «Что считать» → «Серия по N, B, ν или eps…»:** фигура заменяется вариантами с разными значениями выбранной
  величины. Одно задание и один прогон дают файл `.s` на каждое значение.
- **TMCGROUT, «Семейство кривых по N, B, ν…»:** кривые от частоты для каждого значения, зависимость от параметра на одной частоте и
  цветная карта «частота — параметр». Достаточно открыть один файл серии, остальные находятся по заданию.
- **FieldView, карты среды:** к ε, N, Y, B добавлены f_p/f, σ в См/м и ε волны в подмагниченной плазме. Поверх поля рисуется линия
  отсечки (ε = 0), в сведениях — плазменная частота. Частота берётся из самой топологии, задание не нужно.
- **FieldView, «Поле» → «Карта поглощаемой мощности»:** σ|E|²/2 по файлу `.AMP`, а по тактам — поглощённая энергия. Сумма по карте
  совпадает с потерями по S-матрице. Нужны потери в задании и топология ядра X: ядро H потерь в файл не пишет.
- **FieldView, «Поле» → «Анимация по параметру серии»:** поле всех вариантов серии по порядку — как волна перестаёт проходить с ростом N.
  У каждого кадра своя топология и линия отсечки, шкала общая; запись в GIF — как у тактов.
  Если рядом есть файлы `.FAZ`, видно движение волны; «Серия показывает» выбирает волну или амплитуду, время показа
  варианта («на вариант, с») задаётся на панели.

### Изменено

- **Импульс входа показан таким, каким задан.** TPL Designer: у гауссова импульса, радио- и видеоимпульса поле называется
  «Длительность на половине высоты» и содержит именно её, а не постоянную τ; файлы заданий прежние. TMCROS, «Импульс в
  датчике»: вход нарисован со своей амплитудой по правой оси, а не в долях наибольшего; в таблице и под графиком — форма,
  амплитуда, начало и длительность из задания. Если задание после расчёта изменили, окно об этом говорит.
- **TMCROS, TMC_DN:** «Амплитуда входа» по умолчанию — «как в задании»; раньше поле пересчитывалось на амплитуду 1.
- **Окна датчиков:** у импульса без несущей длительность и фронт измеряются по самому импульсу, а не по огибающей, которая шире.
- **Поставка:** в неё больше не входит `gen_lr2.exe` — консольная утилита разработчика, пользователю она не нужна.
- **Руководство (русское и английское):** новая глава «Практикум» — все функции по шагам; она же — `samples\GRAPHS\ИНСТРУКЦИЯ.html`
  и `GUIDE.html`. Описаны датчики поля, сложение импульсов, карты, резонансы, рефлектограмма и остальное новое в 5.2.
- **TPL Designer:** «образцы» переименованы в «шаблоны» — «Взять шаблон», «Библиотека шаблонов», «Все шаблоны», «Мои
  шаблоны», «Сохранить как шаблон…» (по-английски templates). Папка своих шаблонов на диске прежняя
  (`Документы\TPL Designer\Мои образцы`): сохранённые ранее задания остаются на месте.
- **Установщик 5.2** обновляет версии 5.0 и 5.1 на месте: настройки и файлы заданий сохраняются, руководства прежней версии
  заменяются новыми.

### Исправлено

- **TMCROS, TMCGROUT, TMC_DN:** цвета кривых с 6-й по 16-ю различимы на тёмном фоне; 6-я и 8-я были одного цвета.
- **TPL Designer:** при нескольких профилях eps или N цвета каждого теперь соответствуют общим подписям у полосы; длинные
  подписи полосы не обрезаются.
- **TPL Designer:** имена файлов вариантов с общим началом тега (`slab_N1e17`, `slab_N2e17`) читались как `slab_N` + `1e17`, и после
  сохранения менялись. Теперь тег отделяется по «_».
- **TPL Designer:** варианты, которые отличаются только формулой профиля N, B или потерь, при открытии задания сливались в один.
- **TPL Designer:** калькулятор среды открывался маленьким окном; в панели свойств фигуры подписи и поля были прижаты к краям.
- **TMCGROUT, «Баланс мощности и КПД»:** у задания TPL Designer с несколькими частотами излучённая мощность не находилась.
- **FieldView:** контраст и узкие ручные пределы срезали верх и низ волны. Теперь они меняют только цвет, а рельеф всегда
  показывает волну целиком.
- **TPL Designer:** задание, шаги которого отличаются сигналами входов (`<имя>_steps.tpl`), открывается полностью: у каждого
  шага свои задержки, датчик и файлы. Шаг выбирают в строке «Шаг задания» над чертежом. Раньше оставались сигналы одного шага.
- **Сложение импульсов:** у каждого входа показано, когда импульс пришёл, какая добавлена задержка и что получилось; бледная
  кривая — импульс, как он пришёл, яркая — с задержкой. Раньше подписью «приход» была уже сумма, одинаковая у всех входов.
  Окно предупреждает о лучах в другие стороны, когда входы стоят реже длины волны. В задании с шагами задержки
  записываются в шаг своего датчика, имя задания не удлиняется.
- **Знак импульса в датчиках X-ядра** (окна датчиков TMCROS, «Сложение импульсов»): E лежит в плоскости и рисуется вдоль
  своей главной оси, а направление оси выбиралось произвольно, и положительный импульс мог получиться отрицательным.
  Теперь знак E совпадает со знаком Hz; в H-ядре так же согласован знак H с Ez. Величины не изменились.
- **Кнопки ядра TMCROS, FieldView, TMCGROUT, TMC_DN и TPL Designer** открывают программу из папки самого ядра. Раньше ядро
  брало путь из общих настроек, и если его записала другая копия пакета, кнопка запускала чужую программу или ничего не
  открывала. Другая программа, выбранная в «Настройка», сохраняется. Пакетный расчёт (`/Ar`, `/Arb`) эти настройки не меняет.
- **TPL Designer, комплект «ЭПР и радиолокационный портрет»:** контуры крыльев и самолёта в заданиях замкнуты (ядро не
  замыкает `POLYGON_STAT` само), серии пересчитаны. Наибольшая ЭПР крыльев теперь под углом стреловидности: 31,2 дБ·м при
  47,25° и 29,3 дБ·м при 33°, а не при 133° и 148°; самолёт почти не изменился.
- **Ядра H и X:** во время счёта с FieldView до первых 100 тактов держалась надпись «Подготовка». Теперь ход счёта виден сразу и
  обновляется дважды в секунду, на кнопке «Запуск» горит зелёный кружок, а при ожидании FieldView так и написано.
- **TPL Designer, график сигнала порта:** фаза бралась с обратным знаком (в задание она уходила верно); спектр короткого счёта
  рисовался гребёнкой.
- **TPL Designer, свойства порта:** «Применить» округляло рассчитанные задержки до знаков, видимых в полях.
- **TMCGROUT, TMCROS, TMC_DN:** в маленьком окне числа осей не наезжают друг на друга — лишние пропускаются.
- **TMC_DN:** масштаб, сдвиг и смена цветов больше не запускают полный расчёт диаграммы: у больших решёток он занимал
  десятки секунд.
- **TPL Designer:** шаблон «Отрезок волновода» писал в освобождённую память, из-за чего программа изредка могла закрыться со
  сбоем. Задание шаблона не изменилось.
- **TMC_DN:** при чтении серий файлов и в окне дальнего датчика рабочие потоки завершались ошибкой памяти. Windows её гасила, и
  результаты были верными, но программа подтормаживала.
- **FieldView:** закрытие программы с открытыми полями изредка завершалось сбоем.
- **FieldView:** в английском интерфейсе сведения и сообщения поверх поля оставались русскими.
- **TMCROS, TMC_DN:** окна датчиков поля, дуги датчиков и дальнего датчика открывались на русском и в английском интерфейсе.
- **TMCGROUT, TMCROS, TMC_DN:** при смене языка открытые окна графиков оставались частью на прежнем языке; теперь они
  переводятся целиком — кнопки, списки, таблицы, оси и примечания.
- **FieldView:** в английском интерфейсе оставались русскими названия панелей инструментов.
- **FieldView:** поле, открытое рядом с неразвёрнутым окном, появлялось в пустой рамке без высоты.
- **FieldView:** если «Значение в точке» было включено при прошлом запуске, точка стояла в углу поля; теперь — в середине.

Данные, формулы и шкалы прежних графиков не изменились.
- **TMCROS, TMCGROUT, TMC_DN:** при печати подписи главного графика стояли на чёрных плашках, а длинные подписи кривых
  могли обрезаться краем листа.

### English

New tools for viewing the results in the viewers and FieldView, and a Calculate in the kernel button in TPL Designer. The
kernels' computational code, the formulas and the existing file formats have not changed: the results are the same as in
5.1. The kernels can now record the field at sensors (`.sns` files); their window gained the link to TPL Designer and the
`--run` key.

**Added**

- **Polar pattern (TMC_DN, sensor arc in TMCROS):** 0° is at the top and the back lobes are at the bottom. A choice of 0° at
  the top, the main lobe at the top, or 0° on the right as before; angles run counterclockwise or clockwise. On the ring of
  the given level (-3, -10 dB or any other) all crossings with the pattern are marked; the main lobe has its arc highlighted
  and its width written next to it.
- **Color scales in every window with a scale** (FieldView, spectrogram, time-angle and frequency-angle maps, the series
  map, the eps and N profile in TPL Designer): double-click the bar, or right-click it and choose the scale properties.
  Ready scales: HFSS style, CST style, Jet, Viridis, the previous scales of the package and others; phase has its own, with
  the same color at -180° and +180°. You can make your own scale - add, move, remove and recolor its colors; every program
  sees it. Bands, reversed order and limits are adjustable. The choice changes the bar and the picture at once and is
  remembered; the previous scales stay the default.
- **Smooth pulse (TPL Designer, port window):** set by its amplitude, duration from start to end and delay. The pulse starts
  from zero, reaches exactly the given amplitude in the middle and ends exactly after the given duration; with or without a
  carrier.
- **TMCGROUT, TMCROS, TMC_DN:** markers on the graph: Ctrl + click places one, dragging and Ctrl + arrows move it along the
  curve, a right click removes it. Values and differences from marker 1 are shown and printed; the Markers window (Ctrl+M)
  has a table and finds the largest and smallest value in the visible range.
- **TMCGROUT, TMCROS, TMC_DN:** the graphs and the new windows follow a running calculation; the graph fits the window.
- **TMCROS:** signal spectrum: amplitude, decibels, the ratio of two spectra, band width, Hann and Blackman windows, a part
  of the signal by time or between markers; continuous phase and phase difference.
- **TMCGROUT:** phase views (±180°, continuous, group delay, deviation from linear), phase difference, the Smith chart,
  matching analysis (resonances, band, loaded Q, z(f), power balance, matching network).
- **TMC_DN:** polar pattern with beam width and side lobes, all the frequencies of a multi-frequency calculation in one
  document, phase pattern, emitter phases.
- **FieldView:** field profile along a line, signal at a point, difference of two calculations, full screen (F11), a
  blue-green-red scale, a cyclic phase scale.
- **TPL Designer:** a Calculate in the kernel button next to Create task file saves the task and calculates it at once. Opened
  from kernel H or X, it passes the task to that kernel (a new kernel is offered if it is busy); started on its own, or for
  a task of the other kernel, it starts a new kernel, which opens the task and calculates it; the window stays open.
- **TPL Designer:** samples are now called templates: Take a template, Template library, My templates, Save as
  template…; the folder of your own templates on disk has not changed.
- **TMCROS, Viewport → Spectrogram (time - frequency) and Resonances from ringing:** a time-frequency colour picture
  of a signal, and resonance frequencies with Q from the decay after a pulse.
- **TPL Designer, task check before the run:** the grid accuracy in every medium (the kernel's Accuracy, but for
  dielectrics, ports and X-mode plasma), a wall blocking a port, and whether the task fits into the graphics card.
- **Field sensors,** like a probe of the HFSS transient solver: a point, an arc or a line is set in the task (`SENSOR`,
  `SENSOR_ARC`, `SENSOR_LINE` in `#OUTPUT`), the kernel records the field only there, and the viewer draws the plots. The
  calculation does not change: `.t` and `.s` are bit-identical with and without sensors. TPL Designer places sensors with the
  mouse and does not allow them outside the area, on an absorber or closer than three grid steps to its edge, to metal or
  to a magnetic wall. TMCROS shows E, H, the Poynting vector, the pulse shape, spectra, the transfer function, reflections and
  the power through a line; for an arc, a rotatable angle - time surface, colour maps and polar diagrams. Viewport → Pulse at
  the sensor shows the pulse and its amplitude against frequency, with the frequency of maximum, the range holding 90 % of the
  energy and the -3 and -10 dB bands. TMC_DN, File →
  Far sensor, gives the pulse at any distance outside the area from multi-frequency patterns. The model is
  two-dimensional: the field decays as 1/√R. Sample: `samples/GRAPHS/08_SENSOR`.
- **Sensors on the field in FieldView:** the kernels write sensor positions at the end of the topology file and FieldView draws
  them over the field in every animation frame: a point as a named icon, an arc as a row of dots, a line with an arrow of
  positive flow. Topology → Field Sensors (Shift+K) switches them. Without `TOPOLOGY`, positions come from the `.sns` files.
  Earlier programs read the new topology file as before.
- **Summing pulses at a point (TPL Designer, Geometry → Pulse summation…):** any number of ports with any spacing, equal or
  not; the delays that bring the pulses to a sensor together and in phase. Two passes: in the preliminary run every port
  radiates alone and the sensor records its pulse; arrival times and delays are found from the records, and the sum is shown
  before the main run. Horn length, dispersion, dielectrics and reflections are thus included. Delays by geometry and for a
  beam at an angle are available too. The whole signal is shifted with its carrier: both the pulse centre and Faza. Every
  port has a weight. Every port has its own strip with the waveform, peak, arrival time and delay; the sum with and without
  delays is below, on the same time axis. Delays: none, by geometry, by the run, or manual (typed into the table). The window
  stays open beside the drawing: move the sensor with the mouse or the X and Y fields and the preliminary run repeats itself;
  delays that were applied are applied again. One preliminary run serves all the sensors. Field for this sensor writes
  `<name>_steps.tpl`, where every sensor has its own step with its own delays, and calculates the step of the chosen sensor
  with FieldView open. Compare with a run puts the sensor record of the main run over the predicted sum. Sample:
  `samples/GRAPHS/09_FOCUS` (the horn apertures do not overlap).
- **Kernel option `--step=N`:** opens a task and calculates only step N with topology, fields and synchronization on.
- **FieldView follows the kernel through the steps of a task:** when the kernel starts the next step, the FieldView window that
  shows the previous one opens the field of the new step with the same view settings, both for a run of all steps and for step
  by step runs. Finished steps stay open; the three latest keep all their time steps.
- **TPL Designer, the port signal in view:** the signal chart stands next to the fields of the port properties and follows every
  change; the Geometry page shows it for the selected active port, and a click opens the settings. Time and amplitude ticks,
  envelope and pulse center; “whole run” shows the full run time. A warning tells where to put the center of a Gaussian pulse
  whose start is cut off.
- **Map of field maximums (FieldView, Field → Map of |Field| Maximums, Ctrl+M):** the largest |field| of every node over all
  time steps shows where the pulses add up. It grows during the run and gives the values at the sensors. For every time step
  to be counted, turn on field output and Synchronization in the kernel; otherwise the map states how many were counted.
- **TMCROS, TMCGROUT, TMC_DN, chart settings in the extra windows:** the Chart settings button and a right click on the chart,
  in the spectrum, spectrogram, resonance, sensor, pulse, arc, matching and phase windows. Markers (Ctrl + click, drag, arrow
  keys) with readings and differences under the chart; X and Y limits, for example 0 to 1; axis units; a logarithmic axis;
  colour and visibility of every curve; colours of the background, grid, axes and captions; line width. Colours and units
  are remembered. Colour maps and the spectrogram zoom with the mouse wheel.
- **Kernels H and X:** the `--run` key opens a task and calculates it at once without closing the window afterwards.
- **Samples:** `samples/GRAPHS` in the package contains six tasks with finished results and step-by-step instructions
  (RU and EN) for the viewer graphs and the FieldView tools.
- **TMCGROUT:** "S21 on a polar chart..." shows the magnitude from the centre and the phase around, one point per
  frequency, linear or in dB, with a marker table. "|S| in dB and phase together..." puts the magnitude on the left Y
  axis and the phase (or group delay) on the right one, with an optional logarithmic frequency axis. Elements that are
  not among the curves of the document are taken from the `.s` file.
- **TMCGROUT:** "Z, Y, ABCD, non-reciprocity..." shows the impedance, admittance and transfer matrices of two ports (in
  ohms once the port impedance is entered), and S21 and S12 with their difference. S12 and S22 come from the same file
  or from a second file of the document with port 2 excited; without one the window offers a clearly marked assumption.
- **TMCROS, TMCGROUT, TMC_DN:** vector SVG and PDF pictures on a white background: "Save image..." in the Viewport
  window and in every chart window (surfaces and colour maps inside such a file stay raster).
- **TMCROS:** "Reflections along the length, time gate..." shows how far from the port the reflections arise and how strong
  they are (waveguide dispersion is taken into account); a time gate keeps only the first reflection or the part between
  the markers, and |S11| and |S21| are plotted for the whole signal and for the gate. Sample: `samples/GRAPHS/10_REFLECT`.
- **TMC_DN:** "Pattern versus frequency (map)..." shows the patterns of all frequencies as one colour map or surface, the beam
  direction and width versus frequency, the level in a chosen direction and a table of lobes for every frequency.

**Changed**

- **The input pulse is shown exactly as it is set.** TPL Designer: Gaussian pulses are set by their duration at half height
  instead of the constant tau (task files are unchanged). TMCROS, Pulse at a sensor: the input is drawn with its actual
  amplitude on the right axis, and its shape, amplitude, start and duration are taken from the task.
- **TMCROS, TMC_DN:** the input amplitude is “as in the task” by default; it used to be rescaled to 1.
- **Sensor windows:** the duration and rise of a pulse without a carrier are measured on the pulse itself, not on its envelope.

**Fixed**

- **TMCROS, TMCGROUT, TMC_DN:** curves 6 to 16 have distinct colors on the dark background; the 6th and the 8th were the same.
- **TPL Designer:** with several eps or N profiles, the colors of each now match the common labels of the bar; long labels
  are no longer cut.
- **FieldView:** contrast and narrow manual limits cut off the top and bottom of the wave. Now they change only the color, and the
  relief always shows the whole wave.
- **TPL Designer:** a task whose steps differ in the port signals (`<name>_steps.tpl`) opens completely: every step has its own
  delays, sensor and files; the step is chosen above the drawing. Before, the signals of one step were kept.
- **Pulse summation:** every port shows when its pulse arrived, the delay added and the result; the pale curve is the pulse as it
  arrived, the bright one is delayed. The window warns about beams in other directions when the ports are farther apart than the
  wavelength. In a task with steps the delays go into the step of their sensor.
- **Sign of the pulse in X-kernel sensors** (TMCROS sensor windows, Pulse summation): E lies in the plane and is drawn along its
  principal axis; the direction of the axis was arbitrary, so a positive pulse could come out negative. Now E has the sign of
  Hz; in the H kernel the sign of H follows Ez. The magnitudes have not changed.
- **Kernel buttons TMCROS, FieldView, TMCGROUT, TMC_DN and TPL Designer** open the program from the folder of the kernel itself.
  The kernel used to take the path from the shared settings, and if another copy of the package had written it, the button
  started the wrong program or opened nothing. A different program chosen in Config is kept. A batch run (`/Ar`, `/Arb`) does not
  change these settings.
- **TPL Designer, RCS and radar signature kit:** the outlines of the wings and the aircraft are closed in the tasks and the
  series are recalculated; the largest wing RCS is now at the sweep angle (47.25° and 33°).
- **Kernels H and X:** “Preparing” no longer stays on during a run with FieldView: the progress is shown at once and twice a
  second, the Run button has a green light, and waiting for FieldView is stated.
- **TPL Designer:** the port signal chart took the phase with the wrong sign (the task itself was right) and drew the spectrum of
  a short run as a comb; Apply in the port properties rounded the calculated delays to the digits shown.
- **TMCGROUT, TMCROS, TMC_DN:** axis numbers no longer overlap in a small window.
- **TPL Designer:** the “Waveguide section” template wrote to freed memory, which could occasionally crash the program. Its task is
  the same.
- **TMC_DN:** worker threads that read a series of files, and those of the far sensor window, ended with a memory fault. Windows
  suppressed it and the results were right, but the program slowed down.
- **TMCROS, TMC_DN:** the field sensor, sensor arc and far sensor windows opened in Russian in the English interface; open
  chart windows of the viewers were translated only in part when the language was switched.
- **FieldView:** an occasional crash on closing with open fields; Russian messages in the English interface; a field opened in
  an empty frame without height; “Value at Point” placed in the corner of the field. TMC_DN no longer recalculates the
  whole pattern after zooming, shifting or changing colours.
- **TMCROS, TMCGROUT, TMC_DN:** printed labels of the main graph had black boxes behind them, and long curve labels
  could be cut by the edge of the sheet.

---

## [5.1.0] — 2026-12-18

Библиотека комплектов заданий в TPL Designer и исправления дефектов 190–194, 196–205. Формулы узлов прежние; результаты
меняются только там, где действовали дефекты 190 и 191.

### Добавлено

- **TPL Designer:** раздел библиотеки «Комплекты из роликов» — 15 наборов заданий с паспортом, картинками и пакетным
  файлом, который считает весь набор: `run_all.bat` (Windows), `run_all.sh` (Linux, macOS). Состав: волноводные узлы в Н- и
  Е-плоскости, щелевой мост, рупоры, антенна Лалезари, фильтр на диафрагмах, линии передачи, круговая диаграмма,
  безэховая камера, георадар, ЭПР, токамак, факел ракетного двигателя, гиперзвуковой аппарат в плазме.
- **TPL Designer:** своя огибающая сигнала `Amp(t, f)`; таблица «ε по частотам» для многошаговых заданий.

### Изменено

- **Установщик 5.1** обновляет версию 5.0 на месте: настройки и файлы заданий сохраняются, руководства прежней версии
  заменяются новыми.
- Руководство пользователя (русское и английское) дополнено комплектами и исправлениями этой версии.

### Исправлено

- **`#190`** · TMCROS, ядра — Поправка многочастотной S-матрицы считала порт вакуумным: если у порта диэлектрик, плазма, подмагниченная плазма, параметр W или плоская волна, исправленная матрица была не точнее исходной. **Исправлено:** Ядра пишут среду порта в строку `#TMC_GROTS_Port`, TMCROS считает поправку по ней. Ошибка S21: плазма −30,4 → −105,9 дБ, подмагниченная плазма −14,0 → −65,9 дБ, диэлектрик ε = 2,2 −28,9 → −105,6 дБ.
- **`#191`** · Ядра — Две стенки `MAGNETIC`, которые соприкасаются или перекрываются: фаза отражения в их общем углу неверна, часть расчётов расходилась. **Исправлено:** Тип общих узлов назначается по всем стенкам сразу. Задания с одной стенкой не изменились. **Задания с несколькими соприкасающимися стенками нужно пересчитать**.
- **`#192`** · Ядра — В пакетном режиме (`/Ar`, `/Arb`) полоса хода показывала 100 % уже после первого шага. **Исправлено:** Полоса идёт по всем шагам задания.
- **`#193`** · Ядра — Ключи `/Ar`, `/Arb`, `/GPU`, `/CPU` не действовали при запуске из Git Bash: оболочка превращает их в путь. **Исправлено:** Ключ восстанавливается.
- **`#194`** · FieldView — При `X_MIN` или `Y_MIN`, не равных нулю, контуры топологии были сдвинуты относительно поля. **Исправлено:** Контуры рисуются от начала сетки.
- **`#196`** · TPL Designer — У пассивного входа нельзя было задать тип волны (всегда H10): S-матрица устройства в Е-плоскости была неверна. **Исправлено:** Тип волны доступен у любого входа.
- **`#197`** · TPL Designer — Поле «Окно снятия от» S-матрицы не принимало ввод. **Исправлено:** Ввод работает.
- **`#198`** · TPL Designer — Окно снятия S-матрицы не шло за временем счёта при вводе по одной цифре. **Исправлено:** Окно пересчитывается по окончательному значению.
- **`#199`** · TPL Designer — Панель свойств прямоугольника в X-моде уходила за край окна. **Исправлено:** Панель помещается в окно.
- **`#200`** · TPL Designer — Колесо мыши при прокрутке страницы меняло число в поле под курсором. **Исправлено:** Колесо прокручивает страницу и не меняет поля.
- **`#201`** · TPL Designer — Тонкий прямоугольник при привязке к углу области молча не создавался. **Исправлено:** Фигура сохраняется; если размер нулевой — сообщение.
- **`#202`** · TPL Designer — Многошаговое задание с разной ε по шагам открывалось как несколько геометрий, с чужими областью и шагом. **Исправлено:** Одна геометрия и таблица «ε по частотам».
- **`#203`** · TPL Designer — О слишком тонкой магнитной стенке (через неё проходит волна) становилось известно только при расчёте. **Исправлено:** Предупреждение сразу, кнопка «2·DELTA», ограничение толщины при перетаскивании.
- **`#204`** · TPL Designer — Щелчок по входу в списке объектов снимал выделение. **Исправлено:** Вход остаётся выделенным.
- **`#205`** · Ядра — Во время счёта кнопка «Output topology» («Вывод топологии») не переключалась: вместо этого появлялось сообщение о записи файла. **Исправлено:** Кнопка снова переключается в любой момент и без сообщения; файл `.tt` при включении пишет поток расчёта.

### Известные ограничения

- Две стенки `MAGNETIC`, которые касаются одной точкой наискосок, считаются как раньше: результат зависит от порядка блоков.
- Поправка многочастотной S-матрицы приближённая, если среда неоднородна по сечению порта или порты разной ширины
  либо в разных средах: TMCROS предупреждает об этом.

Те же исправления ядер, TMCROS и FieldView для издания на MFC — в версии 1.3.1 (ветка `mfc`).

### English

A library of task kits in TPL Designer and fixes of defects 190–194, 196–205. The node formulas are the same; the results
change only where defects 190 and 191 had an effect.

**Added**

- **TPL Designer:** the “Kits from videos” section of the sample library: 15 sets of tasks with a datasheet, pictures and a
  script that computes the whole set: `run_all.bat` (Windows), `run_all.sh` (Linux, macOS).
- **TPL Designer:** own signal envelope `Amp(t, f)`; an “ε by frequency” table for multi-step tasks.

**Changed**

- **The 5.1 installer** updates version 5.0 in place: the settings and task files are kept, the old manuals are replaced.
- The user manuals (Russian and English) describe the kits and the fixes of this version.

**Fixed**

- **`#190`** · TMCROS, kernels — the multi-frequency S-matrix correction treated every port as a vacuum one. It now takes into account a dielectric, plasma, magnetized plasma, the W parameter and a plane wave; the S21 error drops from −30.4 to −105.9 dB for plasma and from −14.0 to −65.9 dB for magnetized plasma.
- **`#191`** · Kernels — `MAGNETIC` walls that touch or overlap gave a wrong reflection phase in their common corner, and some runs diverged. They are now computed as one wall; tasks with a single wall have not changed. **Recompute the tasks with several touching walls**.
- **`#192`** · Kernels — in batch mode the progress bar showed 100 % after the first step. It now covers all steps.
- **`#193`** · Kernels — the keys `/Ar`, `/Arb`, `/GPU`, `/CPU` did not work when started from Git Bash.
- **`#194`** · FieldView — the topology contours were shifted from the field when `X_MIN` or `Y_MIN` is not zero.
- **`#196`** · TPL Designer — the wave type could not be set for a passive port.
- **`#197`** · TPL Designer — the start of the S-matrix window did not accept input.
- **`#198`** · TPL Designer — the S-matrix window did not follow the computation time typed digit by digit.
- **`#199`** · TPL Designer — the property panel of a rectangle went beyond the window in X-mode.
- **`#200`** · TPL Designer — the mouse wheel changed the numbers in the fields while the page was scrolled.
- **`#201`** · TPL Designer — a thin rectangle snapped to a corner of the domain was silently lost.
- **`#202`** · TPL Designer — a multi-step task with a different ε at each step was opened as several geometries. It is now one geometry with an “ε by frequency” table.
- **`#203`** · TPL Designer — there was no early warning about a magnetic wall that is too thin. The program now warns at once and offers a thickness of 2·`DELTA`.
- **`#204`** · TPL Designer — a click on a port in the object list cleared the selection.
- **`#205`** · Kernels — the “Output topology” button could not be switched during a calculation: a message about writing the file was shown instead. It can be switched at any moment again, and the `.tt` file is written by the calculation thread.

**Known limitations**

- Two `MAGNETIC` walls that touch diagonally at a single point are computed as before: the result depends on the order of blocks.
- The multi-frequency S-matrix correction is approximate if the medium is not uniform across the port, or if the ports have
  different widths or media: TMCROS warns about it.

---

## [5.0.0] — 2026-10-30

Издание на Qt 6: новый интерфейс всех программ при том же расчётном коде. Результаты расчёта совпадают
с версией 1.3 на контрольном наборе заданий (до последнего знака). Последнее издание на MFC — версия 1.3.

### Добавлено

- **Интерфейс на Qt 6** во всех программах; языки — русский и английский.
- **FieldView** на Qt RHI (Direct3D 11 или OpenGL).
- **TPL Designer** — визуальный редактор заданий `.tpl` с импортом моделей STEP, STL и OBJ — вошёл в пакет.
- Окно выбора видеокарты и проверка расчёта на ней: *Config → Compute (GPU)*.

### Изменено

- **Сборка:** MinGW, CMake и Ninja; весь пакет собирается одной командой `build/build_win.sh`.
- **Исходники:** код программ лежит по тем же путям, что и в версии 1.3, оболочка Qt — в подпапках `qt/`,
  общие части — в `src/compat`, `src/gui_common`, `src/resources`.
- **Рефакторинг кода:** удалены наследие DOS и Win16, мёртвый код и файлы вне сборки, сборочный код
  описан полностью, со ссылками на сайт.
- **Сборка без ошибок и предупреждений** компилятора, без ключей `-fpermissive` и `-w`.

### Удалено

- 32-битная сборка: версия 5 выпускается только для 64-битной Windows.

### English

The Qt 6 edition: a new interface for all programs on the same computational code.

**Added**

- **Qt 6 interface** in all programs; Russian and English languages.
- **FieldView** on Qt RHI (Direct3D 11 or OpenGL).
- **TPL Designer**, a visual editor of `.tpl` tasks with import of STEP, STL and OBJ models, is part of the package.
- Video card window and check: *Config → Compute (GPU)*.

**Changed**

- **Build:** MinGW, CMake and Ninja; the whole package is built by `build/build_win.sh`.
- **Sources:** the code of the programs is on the same paths as in version 1.3, the Qt shell is in `qt/` subfolders, common parts are in `src/compat`, `src/gui_common`, `src/resources`.
- **Refactoring:** DOS and Win16 legacy, dead code and files outside the build are removed; the built code is fully described, with links to the website.
- **The build gives no compiler errors or warnings**, without `-fpermissive` and `-w`.

**Removed**

- The 32-bit build: version 5 is released for 64-bit Windows only.

---

## [1.3.0] — 2026-10-29

Новые возможности расчёта (многочастотный режим, ДН по границе, видеокарта, ускорение построения блоков, сетки и блоки больше 2³¹ узлов, замер времени), 171 исправленных дефектов, рефакторинг кода и сборка без предупреждений.

### Добавлено

- **Многочастотный расчёт.** На месте амплитуды входа можно указать файл падающей волны `[имя]` (`.sig`, две колонки «время, значение»): один проход даёт отклик во всей полосе. S-матрица по всей полосе считается в ядре (`SMATRIX` без окна) и в TMCROS; строка `#FREQ` в `.sig` задаёт тоны многотона.
- **Диаграмма направленности по границе области** (краевой режим) и **многочастотная ДН** — файлы ДН на каждый тон; краевой режим включается сам, когда полная ДН не помещается в память.
- **Расчёт на видеокарте** (OpenCL): ключ `/GPU` и пункт меню *Config → Compute on GPU* (win64). Узлы, которых нет на видеокарте, считаются на процессоре; результат совпадает с расчётом на процессоре.
- **Ускорение построения блоков** — параллельный расчёт ε и плазмы в узлах блоков по ядрам процессора (EPSFAST; вторая версия EPSFAST2 — порог 1000 узлов и резерв ядер для системы). Результат бит в бит прежний.
- **Сетки и отдельные блоки больше 2³¹ узлов** — сняты оба ограничения: индексы узлов сетки (`TmcIdx`) и счётчики узлов блока стали 64-битными.
- **Замер времени расчёта** — ключ командной строки `/Time` и строка *Calc. time…* в окне статистики.
- **Коды возврата ядер** 0 / 1 / 2 / 3 (успех / ошибка задания / ошибка расчёта / прервано) и вывод хода и ошибки расчёта в консоль в режимах `/Ar`, `/Arb`.
- Теги блоков `CIRCLE_STAT_B/_Y`, `POLYGON_STAT_B/_Y`, `FILE_N/_B/_Y`, потери проводимостью σ (`*_STAT_S`, См/м).

### Изменено

- **Рефакторинг кода:** удалены мёртвый код и неиспользуемые файлы (315 файлов в `src/`, в том числе старые файлы проектов Visual C++ 6), добавлены документирующие комментарии со ссылками на сайт проекта.
- **Сборка без предупреждений** во всех четырёх конфигурациях (Release и Debug, x64 и Win32): явные приведения типов, аргументы `printf`, неиспользуемые переменные; Debug-конфигурации библиотек приведены к Release (статическая MFC и библиотека C). Debug кладёт файлы в `dist\<платформа>\debug\`.
- Физические константы и имена блоков плазмы X-моды определены в общих заголовках — дополнительные макросы в свойствах проекта X-моды больше не нужны.
- **Лицензия** — Apache License 2.0 (файлы `LICENSE`, `NOTICE`).
- **Установщик 1.3:** обычный пользователь может открывать задания из папки программы (права на запись), ссылка на этот репозиторий, файл `NOTICE`.
- Документация перенесена на сайт проекта [www.tamic.ru](https://www.tamic.ru); из репозитория папка `docs/` удалена.
- Задание: в `#PARM` каждого шага обязательны `X_MIN`, `X_MAX`, `Y_MIN`, `Y_MAX`, `DELTA`, `TIME`, `FREQ`; строка единицы ниже своей величины, единица `N_UNIT` ≠ `m3` и `B_UNIT` ≠ `Tl` — ошибка разбора.

### Исправлено

- Закрыты известные ограничения версии 1.0:
  **`#9`** — ε < 1 в блоке — это эквивалентная плазма (задумано); частота ниже отсечки порта — ошибка расчёта; предупреждения о сочетании ε и плазмы.
  **`#10`** — поглотитель `ABSORBER` в X-моде: индексы шестикомпонентного узла, верный слот проводимости, нагрузка по среде узлов, в подмагниченной плазме — с шлейфами y6, y7.
  **`#12`** — порт X-моды: исправление одобрено автором; порт плоской волны главнее стенок в общих узлах.
  **`#15`** — блоки `CIRCLE_STAT_*` и `POLYGON_STAT_*` с `_B`, `_Y` читаются в свои величины.
  **`#16`** — разбор `N_UNIT` пишет в поля N; единицы, отличные от `m3` / `Tl`, — ошибка разбора.

Дефекты пронумерованы сквозным образом, продолжая нумерацию версии 1.0. Те же списки — в закрытых Issues.

#### 30.09.2026 — дефект 19

- **`#19`** · Разбор задания — Блок `FILE <имя>;` в `#TOPOLOGY` не загружался ни в одной сборке («Missing separator ;»): распределение ε из файла было недоступно. **Исправлено:** Разбор блока больше не затирает строку задания до её чтения; распределение ε снова читается из файла.

#### 07.10.2026 — дефекты 20–21

- **`#20`** · Диаграмма направленности — Краевой режим диаграммы направленности писал `.AMP`/`.FAZ` из массива полос так, будто это вся сетка: мусор в файлах или аварийное завершение. **Исправлено:** Файлы ДН пишутся по раскладке массива полос.
- **`#21`** · Ядра — Блок больше 2³¹ узлов: запись мимо массива, сообщение «память не может быть written». **Исправлено:** Счётчики узлов блока стали 64-битными — блок любого размера считается без порчи памяти.

#### 23.10.2026 — дефекты 22–46

- **`#22`** · Ядра — Ошибка во время счёта (в выражении Amp/Faza, в файле `.sig`, в поглотителе) затиралась на следующем подтакте: итог «OK», код 0, S-матрица и ДН по оборванному сигналу. **Исправлено:** Расчёт останавливается с кодом 2 и текстом ошибки.
- **`#23`** · Ядра — Около 50 пустых строк подряд в задании роняли ядро. **Исправлено:** Пустые строки пропускаются, задание считается.
- **`#24`** · S-матрица — Дописывание в `.s` частоты с другим числом портов портило файл. **Исправлено:** Каждая частота хранится со своей структурой портов.
- **`#25`** · S-матрица — Многочастотный режим без строки `#FREQ` в `.sig`: файл `.s` не создавался, код 0. **Исправлено:** Частоты находятся по спектру сигнала, `.s` создаётся.
- **`#26`** · Диаграмма направленности — Многочастотная ДН без `FIELD_DISTRIBUTION_M` считала все тоны по одному полю. **Исправлено:** Ошибка разбора с подсказкой: нужен `FIELD_DISTRIBUTION_M`.
- **`#27`** · Ядра — Частота ниже отсечки порта давала `nan` во всём поле и итог «OK». **Исправлено:** Ошибка расчёта «Frequency … is below cutoff of port».
- **`#28`** · Разбор задания — Блок длиннее 20 000 символов переполнял стек — аварийное завершение. **Исправлено:** Ошибка «Block N is too long».
- **`#29`** · Диаграмма направленности — Окно ДН кончалось после конца счёта `TIME` — файлов ДН не было, код 0. **Исправлено:** Ошибка расчёта с объяснением.
- **`#30`** · Ядра — Ключи `/d`, `/Ar` распознавались внутри пути к заданию (например, в `\data\`). **Исправлено:** Ключ распознаётся только как отдельное слово вне кавычек.
- **`#31`** · Ядра — При запуске ядра с именем задания без пути файлы результатов могли писаться в корень диска. **Исправлено:** Папка задания берётся из полного пути к файлу.
- **`#32`** · Ядра — При выводе полей ядро до 25 с ждало FieldView на каждом подтакте — расчёт шёл часами. **Исправлено:** В пакетном режиме не ждёт; в обычном после первого тайм-аута не ждёт, пока FieldView снова не прочитает файл.
- **`#33`** · Ядра — Окно «Block information»: многоугольник с 11 и более вершинами портил память. **Исправлено:** Показываются первые 10 вершин.
- **`#34`** · Препроцессор — Служебный файл препроцессора `$$vr$$s.prc` писался в текущую папку процесса. **Исправлено:** Пишется в папку задания.
- **`#35`** · Ядро X — Многочастотная ДН в X-ядре молча считалась на одной частоте. **Исправлено:** X-ядро получает список тонов, как H-ядро.
- **`#36`** · S-матрица — Ошибка перевода сигналов в S-матрицу терялась: `.s` нет, код 0. **Исправлено:** Ошибка доходит до кода возврата (код 2).
- **`#37`** · Ядра — Больше 20 портов — переполнение массива портов. **Исправлено:** Ошибка записи `.s` с объяснением.
- **`#38`** · S-матрица — Нечитаемый `.s` молча заменялся новым — результаты свипа пропадали. **Исправлено:** Файл не трогается, выводится ошибка.
- **`#39`** · S-матрица — Обрезанный файл `.s`: освобождение неинициализированного указателя — аварийное завершение. **Исправлено:** Выводится ошибка чтения.
- **`#40`** · Вьюверы — TMCROS и TMC_DN падали, если файл `.t` не открывался. **Исправлено:** Сообщение «Can't open file».
- **`#41`** · Вьюверы — Клавиши Home/End роняли вьювер, если у графика нет точек. **Исправлено:** Пустые графики пропускаются.
- **`#42`** · Вьюверы — Последняя строка `.tos`/`.soc` без перевода строки теряла символ. **Исправлено:** Символ больше не теряется.
- **`#43`** · FieldView — FieldView: Ctrl+S стирал файл поля до 0 байт. **Исправлено:** Сохранение поверх файла поля отклоняется, файл не меняется.
- **`#44`** · Ядра — Порт из 1–2 узлов молча не работал. **Исправлено:** Ошибка «Port block N has K nodes, need at least 3».
- **`#45`** · Ядра — При нехватке памяти задание оставалось «в счёте», окно не закрывалось. **Исправлено:** Нехватка памяти — ошибка расчёта, код 2.
- **`#46`** · Диаграмма направленности — Тоны многочастотной ДН переходили в следующий шаг задания. **Исправлено:** Сбрасываются между шагами.

#### 24–25.10.2026 — дефекты 47–127

- **`#47`** · Ядра — Номера узлов блоков не проверялись: порт у верхней границы писал за пределы массива (порча памяти). **Исправлено:** Все узлы блока и соседи порта проверяются; выход за сетку — ошибка с номером узла.
- **`#48`** · TMCROS — TMCROS: графики-выражения вида `{…[файл.t]…}` показывали мусор. **Исправлено:** Значения выражения считаются по своей оси и с полной точностью.
- **`#49`** · TMC_DN — TMC_DN: кнопка Hide и крестик закрывали окно расчёта, пока поток ещё работал. **Исправлено:** Окно закрывается только после окончания расчёта.
- **`#50`** · TMC_DN — TMC_DN: Make deviation и Deviation DirPat теряли сектора излучателей и диаграммы элементов. **Исправлено:** Переносятся все поля излучателя.
- **`#51`** · Ядра — Блок FILE: временный массив не освобождался — утечка памяти на каждом шаге. **Исправлено:** Память освобождается на всех путях.
- **`#52`** · Ядра — Сообщения об ошибках блока FILE показывали мусор вместо имени файла и номера блока. **Исправлено:** Аргументы сообщений исправлены.
- **`#53`** · S-матрица — SMATRIX и FIELD_DISTRIBUTION: частота 0, Tmin > Tmax, пропущенная «;» не проверялись — ДН или `.s` молча не получались. **Исправлено:** Ошибка разбора с текстом строки задания.
- **`#54`** · Ядра — Config → Setup записывал в настройки неверные пути внешних программ (редактор ← просмотр сигнала, ДН ← S-матрица). **Исправлено:** Каждой программе — свой путь; программы ищутся рядом с ядром.
- **`#55`** · Ядра — Закрытие окна во время счёта через 30 с уничтожало документ при работающем потоке — аварийное завершение. **Исправлено:** Окно ждёт окончания потока; длинные циклы проверяют отмену.
- **`#56`** · Ядро X — Окно Statistics занижало память X-ядра в 3 раза. **Исправлено:** Память считается по раскладке X-узла.
- **`#57`** · Ядра — Формат вывода из настроек длиной 100 символов затирал соседний формат. **Исправлено:** Длина и вид формата проверяются.
- **`#58`** · Ядра — Два одновременных запуска одного `.tpl` мешали друг другу — «Can't open prepr file». **Исправлено:** У каждого запуска свой временный файл препроцессора.
- **`#59`** · Препроцессор — Ошибка препроцессора без текста подменялась сообщением «Can't open prepr file», мог прочитаться старый временный файл. **Исправлено:** У всех ошибок препроцессора есть текст; старый временный файл удаляется перед прогоном.
- **`#60`** · Препроцессор — Файл, включающий сам себя через `#include`, вешал ядро. **Исправлено:** Ошибка: больше 64 вложенных файлов.
- **`#61`** · Выражения — Ложное «float overflow» в выражении `0.5^200`. **Исправлено:** Переполнение определяется по результату.
- **`#62`** · Препроцессор — Сообщения препроцессора без имени файла или макроса. **Исправлено:** В сообщениях указаны файл, макрос и строка.
- **`#63`** · Выражения — Унарный минус после операции (`2^-1`, `2*-3`) давал ошибку выражения. **Исправлено:** Знак после `= + - * / ^` читается как знак числа.
- **`#64`** · S-матрица — Многочастотная обработка ниже отсечки порта давала `NaN` в `.s`. **Исправлено:** Ошибка с указанием частоты и порта.
- **`#65`** · S-матрица — Многочастотная обработка: при неудачной подгонке или без падающей волны на частоте S молча = 0. **Исправлено:** Ошибка с указанием частоты.
- **`#66`** · S-матрица — Почти вырожденная система при близких тонах давала мусор без ошибки. **Исправлено:** Добавлен относительный порог вырожденности.
- **`#67`** · TMCGROUT — TMCGROUT падал на повреждённом файле HFSS или CST. **Исправлено:** Выводится ошибка чтения.
- **`#68`** · S-матрица — Запись столбца S-матрицы в существующую частоту была верна только для одномодовых портов. **Исправлено:** Структура частоты проверяется; несовпадение — ошибка записи, файл не меняется.
- **`#69`** · Вьюверы — Вьюверы: длинные выражения, пути и имя оси портили память. **Исправлено:** Длины ограничиваются.
- **`#70`** · TMCROS — TMCROS: при перезаписи `.t` во время просмотра не закрывался файл — после ~512 обновлений чтение переставало работать. **Исправлено:** Файл закрывается всегда.
- **`#71`** · TMCROS — TMCROS: неверный номер порта или оборванная строка `.t` давали мусор вместо ошибки. **Исправлено:** Строки проверяются, выводится ошибка.
- **`#72`** · Вьюверы — Вьюверы: ручная правка строки шрифта в документе приводила к неопределённому поведению. **Исправлено:** Разбор строки исправлен.
- **`#73`** · TMCROS — TMCROS: скрытые графики запрашивали память мусорного размера («out of memory»). **Исправлено:** Размер обнуляется.
- **`#74`** · Вьюверы — Формат подписи осей из настроек со знаком `%` ронял вьювер при каждом запуске. **Исправлено:** Формат проверяется.
- **`#75`** · Вьюверы — Add characteristics: график из соседней или родительской папки записывался с неверным путём. **Исправлено:** Относительный путь строится верно.
- **`#76`** · Вьюверы — Save As в другую папку ломал относительные пути графиков. **Исправлено:** Пути пересчитываются под новую папку.
- **`#77`** · Вьюверы — Путь к документу или редактору с пробелами не работал; описатели процессов не закрывались. **Исправлено:** Пути в кавычках, описатели закрываются.
- **`#78`** · Вьюверы — Диалог Characteristics удалял из файла графики после двадцатого. **Исправлено:** Все графики сохраняются.
- **`#79`** · TMCROS — TMCROS, T→S: ошибка экспорта терялась, экспорт выполнялся дважды, пути портились. **Исправлено:** При ошибке диалог не закрывается, пути верные.
- **`#80`** · Вьюверы — Графики-выражения: значения |S| < 5·10⁻⁷ становились нулём, ошибка вычисления «залипала» и обнуляла график, на фазе появлялись ложные ступени. **Исправлено:** Полная точность значений, ошибка сбрасывается, фаза разворачивается верно.
- **`#81`** · TMC_DN — TMC_DN: кэш ДН проверялся только по времени — после копирования файлов показывалась старая ДН. **Исправлено:** Кэш проверяется по подписи `.DAT`.
- **`#82`** · TMC_DN — TMC_DN: в папке только для чтения ДН не показывалась. **Исправлено:** Служебные файлы не обязательны для построения.
- **`#83`** · TMC_DN — TMC_DN: причина ошибки построения не показывалась, у ошибочного графика писалось «Knd = 0 dB». **Исправлено:** Причина в подписи графика.
- **`#84`** · TMC_DN — TMC_DN: `nan` у одного излучателя портил всю ДН без сообщения. **Исправлено:** Ошибка с номером излучателя; нулевая ДН — отдельное сообщение.
- **`#85`** · TMC_DN — TMC_DN: окно расчёта не закрывалось без графиков; деление на ноль. **Исправлено:** Окно закрывается, деления на ноль нет.
- **`#86`** · FieldView — FieldView: ошибка чтения кадра не показывалась; сжатый файл перечитывался каждые 50 мс, ядро ждало 25 с. **Исправлено:** Ошибка выводится, кадр перечитывается только после записи.
- **`#87`** · Разбор задания — Блок FILE искал файл только в текущей папке и без расширения `.eps`. **Исправлено:** Файл ищется и в папке задания с `.eps`.
- **`#88`** · Ядра — Statistics и View → Topology во время счёта читали данные, которые меняет поток счёта. **Исправлено:** Во время счёта выводится сообщение.
- **`#89`** · Ядра — Запуск внешних программ: дочерний процесс наследовал открытые файлы, описатели не закрывались. **Исправлено:** Наследование отключено, описатели закрываются.
- **`#90`** · Ядра — Звуковой сигнал в конце каждого шага в режиме `/Arb` добавлял 1,3 с на шаг. **Исправлено:** В пакетном режиме сигнала нет.
- **`#91`** · Диаграмма направленности — H-ядро: ошибка автоматического экспорта ДН (`TMC_AUTO_DN`) превращала успешный расчёт в код 2. **Исправлено:** Предупреждение в консоль, код 0.
- **`#92`** · Ядра — Падающая волна из `.sig`: Faza молча не использовалась, номер строки в сообщении был неверен. **Исправлено:** Предупреждение о Faza, верный номер строки.
- **`#93`** · Разбор задания — Табуляция после ключевого слова давала «Unknown keyword». **Исправлено:** Табуляция считается пробелом.
- **`#94`** · Разбор задания — Строка задания длиннее 20 000 символов молча обрезалась. **Исправлено:** Ошибка с указанием строки.
- **`#95`** · Разбор задания — Сообщения разбора: время порта в единицах длины, отрицательный номер блока, «left/right» у INPUT_Y. **Исправлено:** Тексты сообщений исправлены.
- **`#96`** · Диаграмма направленности — Файлы `.DAT` тонов ДН с разницей частот меньше 1 МГц получали одинаковые имена и затирали друг друга. **Исправлено:** В имени столько знаков, сколько нужно для различия.
- **`#97`** · Ядра — Сетевые пути `\\server\share` и точка в имени папки ломали имена выходных файлов. **Исправлено:** Пути разбираются верно.
- **`#98`** · Разбор задания — `T 1.7;` молча означал блок 1. **Исправлено:** Номер блока должен быть целым — иначе ошибка.
- **`#99`** · Диаграмма направленности — Занятый файл распределения или ДН — тихий отказ через 20 с с ложной причиной. **Исправлено:** Ошибка с именем файла и причиной.
- **`#100`** · Препроцессор — Препроцессор читал память перед началом буфера. **Исправлено:** Добавлены проверки границ.
- **`#101`** · Препроцессор — Строка длиннее 500 000 символов после подстановки макросов теряла символ. **Исправлено:** Символ сохраняется.
- **`#102`** · Препроцессор — Утечки памяти и файлов на путях ошибок препроцессора. **Исправлено:** Ресурсы освобождаются.
- **`#103`** · Препроцессор — `#include` в последней строке без перевода строки терял последний символ имени. **Исправлено:** Символ не теряется.
- **`#104`** · Препроцессор — Пути длиннее 511 символов в препроцессоре писались за буфер. **Исправлено:** Длина проверяется.
- **`#105`** · Выражения — Выражения `()` и `(-)` молча давали 0; сообщения об ошибках были перепутаны; бесконечный цикл вешал ядро. **Исправлено:** Пустое выражение — ошибка, тексты верные, цикл ограничен 10 000 000 итераций.
- **`#106`** · S-матрица — Чтение `.s`: утечки памяти, номер входа брался неверно, поля файла не проверялись. **Исправлено:** Исправлено; все `.s` образцов читаются как раньше.
- **`#107`** · Вьюверы — Вьюверы: вырожденные диапазоны осей (0/0, log 0), комментарий `!` в строке, точка в пути, пересоздание удалённого документа, сетевые пути. **Исправлено:** Все случаи обрабатываются.
- **`#108`** · TMC_DN — TMC_DN: оборванная строка излучателя принималась; знак `%` в пути ломал сообщение. **Исправлено:** Строка проверяется, путь выводится как есть.
- **`#109`** · Препроцессор — Очень длинное имя в `#include` портило память (критическая). **Исправлено:** Длина проверяется до склейки пути.
- **`#110`** · Препроцессор — `#include ..\имя` читал файлы вне папки задания. **Исправлено:** Включаемый файл должен лежать в папке задания или вложенной.
- **`#111`** · Ядра — Формат номера такта из настроек передавался прямо в `fprintf`. **Исправлено:** Формат проверяется, неверный заменяется стандартным.
- **`#112`** · Ядра — Два ядра в одной папке писали один `.t` — файл тихо портился. **Исправлено:** `.t` открывается с запретом записи для других процессов.
- **`#113`** · Ядра — Ключи `/arb`, `/ARB` не распознавались — окно ждало пользователя. **Исправлено:** Ключи без учёта регистра.
- **`#114`** · Ядра — Длинный путь к заданию — «Can't open file» без причины. **Исправлено:** Сообщение с длиной пути и пределом.
- **`#115`** · S-матрица — Больше 99 частот в одном `.s` обнаруживалось только после всего расчёта. **Исправлено:** Проверяется при разборе задания.
- **`#116`** · Ядра — Ожидание занятого `.t` длилось 32–48 с вместо 20. **Исправлено:** Ровно 20 с по часам.
- **`#117`** · Видеокарта — `/GPU:n` с несуществующей видеокартой молча считал на карте 0. **Исправлено:** Расчёт на процессоре с объяснением.
- **`#118`** · Видеокарта — `/CPU` и `/GPU` вместе — побеждал `/GPU`. **Исправлено:** `/CPU` главнее.
- **`#119`** · TMC_DN — TMC_DN: огромное число излучателей в `.DAT` — аварийный выход. **Исправлено:** Число проверяется по размеру файла.
- **`#120`** · TMCROS — TMCROS: большой `.t` читался дважды — открытие выглядело зависшим. **Исправлено:** Один проход.
- **`#121`** · Ядра — Внешние программы и `OpenCL.dll` запускались по имени без пути (можно подменить файлом в папке задания). **Исправлено:** Ищутся только в надёжных папках.
- **`#122`** · Препроцессор — Длинное имя макроса `#define` переполняло буфер на стеке — аварийное завершение. **Исправлено:** Имена хранятся в куче.
- **`#123`** · Препроцессор — 2000 директив `#define` — препроцессор работал минуты. **Исправлено:** Один проход вместо квадратичного.
- **`#124`** · Вьюверы — Длинное имя шрифта в документе вьювера переполняло буфер — падали все три вьювера. **Исправлено:** Имя ограничивается.
- **`#125`** · Вьюверы — Длинное имя графика в `.tos`/`.soc`/`.dop` переполняло буфер — падали все три вьювера. **Исправлено:** Буферы по длине строки.
- **`#126`** · Вьюверы — Длинный путь к открываемому файлу переполнял буфер вьювера. **Исправлено:** Длина проверяется до склейки.
- **`#127`** · S-матрица — Повреждённый `.s` (число портов, длина имени) приводил к аварийному завершению. **Исправлено:** Поля проверяются, выводится ошибка чтения.

#### 26.10.2026 — дефекты 128–154

- **`#128`** · Выражения — Число с порядком перед операцией (`1.24e+17*(…)`, `1e18`) не читалось. **Исправлено:** Читается.
- **`#129`** · Выражения — `x^y` отвергал любое основание ≤ 0, даже `(−2)^2`. **Исправлено:** При целом показателе считается.
- **`#130`** · Разбор задания — `CIRCLE_STAT_B/_Y`, `POLYGON_STAT_B/_Y` молча читались как концентрация N (дефект 15). **Исправлено:** Читаются в свои величины.
- **`#131`** · Ядро X — X-ядро: неверный знак коэффициента узла «плазма в поле B» — резонанс уходил на частоту Найквиста. **Исправлено:** Знак по формуле (5.49) диссертации автора; топология пишется с полем B.
- **`#132`** · Ядра — На части сеток терялся последний столбец или строка. **Исправлено:** Число узлов считается один раз при чтении границ.
- **`#133`** · S-матрица — Амплитуда входа Amp ≠ 1 искажала S-матрицу (Amp = 2 давал 2·S). **Исправлено:** S = Uo/Up — делится на падающую волну.
- **`#134`** · S-матрица — Частота SMATRIX ≠ FREQ шага: S считалась на FREQ, а подписывалась чужой частотой. **Исправлено:** Ошибка разбора шага.
- **`#135`** · Ядра — Наклонные стенки металла, поглотителя и магнитной стенки — с дырами. **Исправлено:** Стенки сплошные.
- **`#136`** · Ядра — Фаза входа в градусах переводилась неверно (90° → −5156 рад). **Исправлено:** Перевод исправлен.
- **`#137`** · Ядро X — Узел «диэлектрик + плазма» и поле B в диэлектрике без плазмы считались молча. **Исправлено:** Предупреждения с числом таких узлов.
- **`#138`** · Ядро X — Поглотитель и магнитная стенка X-ядра брали не тот элемент проводимости (дефект 10). **Исправлено:** По формуле (7.54) диссертации; X-ядро = H-ядро = теория.
- **`#139`** · Ядра — Гашение узла позади порта в подтактах 2 и 3 было сдвинуто. **Исправлено:** Одинаково во всех подтактах.
- **`#140`** · Ядра — Прямоугольный поглотитель: округление разрывало двойное кольцо. **Исправлено:** Кольцо замкнуто.
- **`#141`** · Ядра — Координаты и время передавались в формулы с 6 значащими цифрами. **Исправлено:** Полная точность.
- **`#142`** · TMC_DN — TMC_DN: КНД и КИП зависели от масштаба амплитуд и считались по-разному для малого и большого числа излучателей. **Исправлено:** Одна схема для любого числа излучателей.
- **`#143`** · Диаграмма направленности — Окно ДН удлинялось на лишний период и могло уйти за TIME. **Исправлено:** Без лишнего периода.
- **`#144`** · Ядра — Части блоков за границей области прижимались к крайнему столбцу. **Исправлено:** Точки дальше полушага за границей отбрасываются.
- **`#145`** · Разбор задания — Блоки `FILE_N`, `FILE_B`, `FILE_Y` уводили значения в ε. **Исправлено:** Плазма из файла читается в свои величины.
- **`#146`** · Ядра — Круг с FImax точно 2π давал пустой блок или «луч». **Исправлено:** Полный круг.
- **`#147`** · Ядро X — Потери Y зависели от шага сетки. **Исправлено:** Новые блоки `*_STAT_S`: проводимость σ в См/м, не зависит от шага.
- **`#148`** · S-матрица — Многочастотная обработка не учитывала окно SMATRIX. **Исправлено:** Окно Tmin…Tmax учитывается, без окна — весь счёт.
- **`#149`** · Выражения — Цепочка степеней `2^3^2` считалась как `(2^3)^2`. **Исправлено:** `2^(3^2)`, как в математике.
- **`#150`** · Ядра — Магнитный круг вёл себя иначе, чем магнитный многоугольник, у краёв области. **Исправлено:** Одинаково.
- **`#151`** · S-матрица — Ошибка S-матрицы на одном шаге обрывала весь свип. **Исправлено:** Свип идёт дальше, шаги с ошибкой перечисляются в конце.
- **`#152`** · Ядра — Угловые узлы порта брали несуществующего соседа из узла (0,0). **Исправлено:** Явный ноль.
- **`#153`** · Разбор задания — `t` и `f` в параметре W порта молча брали значения предыдущего блока. **Исправлено:** Ошибка разбора.
- **`#154`** · Вьюверы — Разворот фазы в графиках-выражениях TMCROS и TMCGROUT нельзя было включить. **Исправлено:** Флажок «Разворот фазы» в настройках.

#### 29.10.2026 — дефекты 155–189

- **`#155`** · Разбор задания — Строка единицы ниже своей величины в `#PARM` молча не действовала. **Исправлено:** Ошибка разбора с рекомендацией.
- **`#156`** · Ядро X — X-ядро: порт плоской волны, которого касается стенка MAGNETIC, не согласовывался (|S11| 0,5). **Исправлено:** Узлы порта главнее стенок; пустой канал |S11| = 1,8·10⁻⁷.
- **`#157`** · S-матрица — Пары нулевых отсчётов в окне SMATRIX молча занижали |S|. **Исправлено:** Предупреждение (усреднение прежнее).
- **`#158`** · Ядро X — X-ядро: поглотитель и стенка MAGNETIC в подмагниченной плазме считались без шлейфов y6, y7. **Исправлено:** По формуле (7.55) диссертации.
- **`#159`** · TMC_DN — TMC_DN: сектор излучателя, содержащий одновременно 0° и 180°, считался пустым — излучатель выпадал из ДН. **Исправлено:** Углы приводятся к [0; 2π).
- **`#160`** · Разбор задания — Параметры X_MIN…FREQ, пропущенные в шаге, молча брались из предыдущего шага. **Исправлено:** Все семь параметров обязательны в каждом шаге.
- **`#161`** · Ядро X — Поглотитель в диэлектрике работал как граница «диэлектрик — вакуум» (|S11| 0,16 при ε = 2). **Исправлено:** Нагрузка по среде каждого узла (|S11| 0,0036).
- **`#162`** · Ядра — Вес узла круга и многоугольника считался по диагональным точкам — круг «худел». **Исправлено:** По соседям по сторонам, как у прямоугольника.
- **`#163`** · Ядро X — X-ядро: если добавка ε и плазма в узле в сумме дают 0 — `NaN` во всём поле. **Исправлено:** Такой узел — вакуум.
- **`#164`** · TMCGROUT — TMCGROUT: формула `{{…}}` рисовала неверную кривую. **Исправлено:** Ошибка записи формулы.
- **`#165`** · Препроцессор — Препроцессор: путь длиннее 511 символов писался за буфер на стеке. **Исправлено:** Ошибка.
- **`#166`** · Ядра — Run all: после отказа создать поток счёта все следующие запуски игнорировались. **Исправлено:** Состояние сбрасывается.
- **`#167`** · Ядро X — Окно Block: у блоков плазмы X-ядра не было подписей границ. **Исправлено:** Подписи есть.
- **`#168`** · Видеокарта — Видеокарта: память блока оценивалась 20 байт на узел вместо 28; ошибка создания вычислительного ядра не проверялась. **Исправлено:** Оценка и проверка исправлены.
- **`#169`** · Разбор задания — Разбор `N_UNIT` писал в поля B (дефект 16); множители единиц в расчёте не применялись. **Исправлено:** Поля N; единица, отличная от `m3` / `Tl`, — ошибка разбора.
- **`#170`** · Диаграмма направленности — Фаза в `.FAZ` при `ANGLE_UNIT gradus` читалась как радианы. **Исправлено:** Переводится по единице.
- **`#171`** · Диаграмма направленности — Проверка единиц времени ДН сравнивала величину саму с собой. **Исправлено:** Сравнение исправлено.
- **`#172`** · Выражения — Переполнение в выражениях проверялось по пределу float и только сверху. **Исправлено:** Предел double, по модулю.
- **`#173`** · Выражения — Имя функции в выражении сравнивалось с символами за концом подстроки. **Исправлено:** Длина проверяется.
- **`#174`** · Выражения — Символ возврата каретки не удалялся при разборе строки. **Исправлено:** Удаляется.
- **`#175`** · Препроцессор — Препроцессор писал ненужный служебный файл; без права записи в папку — ошибка. **Исправлено:** Файл не пишется.
- **`#176`** · Препроцессор — При ошибке `#include` всё равно писался файл результата препроцессора. **Исправлено:** Не пишется, возвращается ошибка.
- **`#177`** · Препроцессор — `#define` в последней строке без перевода строки терял последний символ. **Исправлено:** Символ не теряется.
- **`#178`** · S-матрица — Чтение `.s` при нехватке памяти на первом элементе возвращало успех. **Исправлено:** Ошибка.
- **`#179`** · S-матрица — Файл CST: ненайденная пара портов молча бралась из первого столбца. **Исправлено:** Ошибка чтения.
- **`#180`** · S-матрица — Запись `.s` при единицах частоты не в ГГц ставила неверную частоту. **Исправлено:** Частота ставится в герцах.
- **`#181`** · Вьюверы — Графики-выражения: последний отсчёт не учитывался (24 места в трёх вьюверах). **Исправлено:** Учитывается.
- **`#182`** · S-матрица — Многочастотная обработка: вид сигнала (импульс или многотон) определялся по всей записи, а не по окну. **Исправлено:** По точкам окна.
- **`#183`** · TMCROS — T→S: S считалась на частоте из `.t`, а записывалась под другой — без сообщения. **Исправлено:** Предупреждение при расхождении.
- **`#184`** · TMC_DN — TMC_DN: проверка номера излучателя пропускала выход за массив на единицу. **Исправлено:** Исправлено.
- **`#185`** · TMC_DN — TMC_DN: Save As предлагал расширение `.tos` вместо `.dop`. **Исправлено:** `.dop`.
- **`#186`** · TMC_DN — TMC_DN открывал документ TMCROS (`.tos`). **Исправлено:** Сообщение, что это документ TMCROS.
- **`#187`** · TMC_DN — TMC_DN: проценты хода расчёта верны только для 1000 углов. **Исправлено:** Считаются от числа углов.
- **`#188`** · FieldView — FieldView: координата входа по Y бралась из X. **Исправлено:** Исправлено.
- **`#189`** · FieldView — FieldView: дуга контура выходила за сектор. **Исправлено:** Конец отрезка ограничен сектором.

### Известные ограничения

- **`#18`** — распределение ε из файла сохраняется только для прямоугольника; для круга и многоугольника ε задаётся формулой. Решение — за автором.
- Параметры `HEIGHT` и `DELTA_T_MECHANICAL` разбираются, но на расчёт не влияют.

---


## [1.0.0] — 2026-07-30

Первый публичный выпуск. Пакет переведён с исторической платформы **win16/win32**
(ранние версии Visual C++) на современную сборку **win32 + win64** в Visual Studio 2026
(toolset v145), исходное дерево реорганизовано, документация написана заново.

### Добавлено

- **Сборка под win64.** Все 6 библиотек и 6 программ собираются под x64. Ранее пакет
  существовал только в 16- и 32-разрядном виде. Перечень правок портирования —
  в инструкции по сборке на сайте проекта.
- **Единое дерево исходников.** Один комплект кода в `src/` для обеих разрядностей;
  результаты сборки разделены по `dist/win32/` и `dist/win64/`. Дублирования кода нет.
- **Property sheets** (`build/Common.props`, `LibOutput.props`, `ExeOutput.props`) —
  централизованная настройка путей к заголовкам, библиотекам и папкам вывода.
  Жёсткие пути вида `D:\work\...`, `E:\WORK\...`, `c:\tmc\exe\...` удалены из всех проектов.
- **Общее решение `src/tamic.slnx`** — сборка всех 12 проектов сразу, с автоматическим
  порядком зависимостей.
- **Расчёт плазмы в X-моде.** Поддержаны блоки `.tpl`:
  `RECT_STAT_N` — концентрация электронов N (м⁻³) → плазменная частота;
  `RECT_STAT_B` — внешнее магнитное поле подмагничивания B (Тл) → циклотронная частота;
  `RECT_STAT_Y` — нормированные потери плазмы.
  Величины B и Y действуют совместно с перекрывающим блоком `RECT_STAT_N`.
- **Диаграмма направленности из X-моды** (`#13`). Ядро `tmc_rtx` создаёт файлы `.AMP`,
  `.FAZ`, `.DAT`. Ранее их формировала только H-мода: в X-ядре вызовы интегратора поля
  были отключены авторами ещё в версии 2006 года. Шаг обхода узлов параметризован
  (H — 2 компоненты на узел, X — 6), поэтому поведение H-моды не изменилось.
  Проверка на рупорной задаче: ДН X-моды совпадает с H-модой, корреляция Пирсона 0.999992.
- **Визуализация плазмы в FieldView.** Меню **View → Eps → Type** и кнопки панели
  инструментов **EPS · N · B · Y**: отображение диэлектрической проницаемости,
  концентрации, магнитного поля или потерь. Кнопки N/B/Y активны, только если в открытом
  файле поля есть соответствующие данные.
- **Диалог безопасного закрытия при счёте** (`#14`). При закрытии окна во время расчёта
  выводится запрос «Computation in progress. Stop and close?»: «Да» — счёт останавливается
  и окно закрывается, «Нет» — расчёт продолжается.
- **Проверка входной проницаемости** (`#9`, частично). При загрузке `.tpl` проверяется
  проницаемость на входном порту: при ε ≤ 0 выводится сообщение об ошибке и расчёт не
  запускается. Правило: ε = 1 + Δε, где Δε — заданное в блоке значение.
- **Ссылка на документацию в окне «О программе»** — во всех шести программах пакета.
- **Установщик** пакета (Inno Setup) — публикуется в разделе Releases.
- **Документация.** Полный комплект на русском языке:
  руководства пользователя по всем шести программам,
  документация на код (11 модулей),
  инструкции по сборке для win32 и win64,
  описание архитектуры,
  справочник входного языка `.tpl`.

### Изменено

- **Расчёт переведён в двойную точность** (`#11`). В общем заголовке `src/Include/Typerth.h`
  активирован режим `_PREC_DOUBLE` вместо `_PREC_FLOAT`. Пересобран весь конвейер —
  6 библиотек, 2 ядра, 3 вьювера и FieldView, под обе платформы.
  **Следствие формата:** размер элемента поля стал 8 байт вместо 4. Формат
  самоописывающийся (поле `#Accuracy`), все читатели пересобраны и понимают его корректно;
  бинарные файлы, посчитанные ранее в одинарной точности, следует пересчитать.
  Математика расчёта не менялась — изменена только точность представления.
- **Раскладка файла `.s`** приведена в соответствие с форматом (см. `#17`). Файлы
  S-матриц, посчитанные до исправления, содержат значения в смещённых ячейках и требуют
  пересчёта.

### Исправлено

- **`#1` · Кнопка «Статистика» закрывала программу.** H- и X-ядра завершались без
  сообщения при вызове окна статистики (Shift+F4). Причина — некорректная инициализация
  поля в конструкторе диалога.
- **`#2` · FieldView не собирался из-за OpenGL.** Всё необходимое входит в Windows SDK;
  отдельная установка GLEW/GLFW не требуется. Настройка описана в инструкции по сборке.
- **`#3`, `#4` · Отсутствовали исходники** библиотеки `exprint` и вьювера `TMC_DN`
  (`DiaNapGr`) — найдены и включены в дерево.
- **`#5` · «Encountered an improper argument»** при запуске вьюверов.
- **`#6` · Ядра и FieldView падали при открытии файла** с кодом `0xC0000409`
  («Параметр задан неверно»). Причина — вызов `CRecentFileList::Add` без инициализации
  OLE и без заданного ключа реестра: MFC бросала необработанное исключение до начала
  чтения документа. Добавлены `AfxOleInit()` и `SetRegistryKey(...)` в оба ядра
  и в FieldView.
- **`#7` · `TEST_EPS.TPL` выдавал «Параметр задан неверно».** Опечатка в индексе при
  поиске расширения в имени S-файла (`[i]` вместо `[j]`) приводила к выходу за границу
  строки; современная MFC на этом бросает исключение.
- **`#8` · Вьюверы TMCROS и TMCGROUT не запоминали тип оси** X/Y между запусками.
  Символ-разделитель параметров в реестровой строке был повреждён при смене кодировки
  исходников, из-за чего разбор сохранённых настроек не находил границы полей.
- **`#11` · Рост и «ребристость» поля в X-моде.** Схема X-моды бездиссипативна и
  маргинально устойчива (собственное число оператора такта ≈ 1,0): в одинарной точности
  ошибка округления систематически накапливалась и раскачивала поле примерно на 0,1 %
  за такт. H-мода устойчива и в одинарной точности. После перевода в double результат
  совпал с эталонным расчётом 2006 года до шести значащих цифр.
- **`#12` · `nan` и `-inf` в X-моде на задачах с металлическими стенками и диэлектриком.**
  Узлы правого входного порта каждый подтакт обрабатывались дважды — сначала как
  граничное условие, затем как свободные внутренние узлы в схеме рассеяния. Эта связка
  давала самораскачку. Узлы входных портов исключены из свипа рассеяния, порт управляется
  только граничным условием. Проверено для всех четырёх типов портов (левый, правый,
  верхний, нижний).
- **`#13` · X-мода не создавала файлы диаграммы направленности** — см. раздел «Добавлено».
- **`#14` · Зависание при закрытии окна во время счёта.** Ожидание завершения расчётного
  потока выполнялось активным циклом без разбора очереди сообщений, а поток при остановке
  отправлял синхронные сообщения в главное окно — возникала взаимоблокировка, процесс
  снимался только через диспетчер задач. Ожидание заменено на вариант с прокачкой
  сообщений.
- **`#15` · Подмагничивание и потери плазмы не действовали.** Диспетчер блоков сравнивал
  теги `RECT_STAT_N` / `_B` / `_Y` по длине более короткого тега, поэтому `_B` и `_Y`
  распознавались как `_N`, а их значения попадали в слот концентрации; ветки `_Y`
  не существовало вовсе. Сравнение исправлено на полную длину тега, обработка `_Y`
  добавлена.
- **`#17` · Элемент S22 не записывался в файл `.s` никогда.** Вектор отклика писался
  в плоский массив подряд, тогда как он представляет собой столбец матрицы и требует
  шага, равного размерности. В результате ячейка S22 оставалась незаполненным маркером,
  а S12 и S21 менялись местами. На симметричных задачах подмена почти незаметна
  (при взаимности S12 = S21), поэтому дефект долго не проявлялся. Исправлены три строки
  индексации; регрессионная сверка 168 значений показала расхождение 0,000e+00 —
  ни одно вычисленное число не изменилось, значения лишь встали на свои места.

### Известные ограничения (на 30.07.2026; закрыты в 1.3, кроме последнего пункта)

- **`#9` · Валидация знака проницаемости — закрыта частично.** Проверяется только
  проницаемость на входном порту. Проверка знака в расчёте диэлектрических блоков и
  проверка сопротивления порта пока не проверяют допустимые диапазоны.
- **`#10` · Блок `ABSORBER` в X-моде.** К шестикомпонентному узлу X-моды применялась
  двухкомпонентная процедура поглощения от H-моды, из-за чего запись шла в чужие ячейки
  массива и расчёт расходился. Индексация переведена на шестикомпонентную раскладку —
  расхождение устранено, но сама формула поглощающей границы осталась H-модовой,
  без перекрёстных плазменных членов.
- **`#12`** — исправление работает и проверено на всех типах портов; изменение
  затрагивает численный результат у задач с внутренними портами.
- **`#15` · Тот же дефект сравнения тегов сохраняется** для блоков `CIRCLE_STAT_N` / `_B`
  и `POLYGON_STAT_N` / `_B`, ветки `_Y` для них отсутствуют. До исправления следует
  пользоваться блоками `RECT_STAT_*`.
- **`#16` · Единицы `N_UNIT` и `B_UNIT` не влияют на расчёт.** Параметры разбираются, но
  их значения нигде не читаются: концентрация всегда трактуется в м⁻³, магнитная
  индукция — в теслах. Дополнительно функция разбора `N_UNIT` записывает результат
  в поля единицы B. Дефект скрытый и сейчас ни на что не влияет; исправление осмысленно
  только вместе с решением, подключать ли единицы к расчёту.
- Параметры `HEIGHT` и `DELTA_T_MECHANICAL` разбираются, но на расчёт не влияют.

---

[1.3.0]: https://github.com/klimov-kn/TMC_Suite/releases/tag/v1.3
[1.0.0]: https://github.com/klimov-kn/TMC_Suite/releases/tag/v1.0
