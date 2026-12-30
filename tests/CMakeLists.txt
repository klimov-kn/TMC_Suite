# Проверки вьюверов (Qt Test + CTest). Собираются только с -DTMC_BUILD_TESTS=ON (build/test_win.sh).
#
# Каждая проверка — отдельная программа: у вьюверов одинаковые имена классов (CTMCGROUTView и др.),
# в одну программу их не собрать.

find_package(Qt6 REQUIRED COMPONENTS Test)
add_custom_target(tmc_tests)
# Проверки — не в папке готовых программ: рядом с ядрами окна запускают настоящий расчёт.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
# Готовые программы пакета: проверки с настоящими ядрами.
if(WIN32)
  set(TMC_TEST_BIN ${CMAKE_SOURCE_DIR}/dist/win64/bin)
else()
  set(TMC_TEST_BIN ${CMAKE_SOURCE_DIR}/dist/linux-x86-64/bin)
endif()
if(WIN32)
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/manifest.rc "1 24 \"${CMAKE_SOURCE_DIR}/src/resources/tmc.manifest\"\n")
  add_library(tmc_test_manifest OBJECT ${CMAKE_CURRENT_BINARY_DIR}/manifest.rc)
  set_target_properties(tmc_test_manifest PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
endif()

# tmc_add_test(<имя> FILES <файлы> LIBS <библиотеки> [PRELUDE])
#   PRELUDE — подставить преамбулу слоя MFC (проверка включает заголовки вьювера).
function(tmc_add_test name)
  cmake_parse_arguments(A "PRELUDE" "" "FILES;LIBS" ${ARGN})
  add_executable(${name} ${A_FILES})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
  target_link_libraries(${name} PRIVATE ${A_LIBS} Qt6::Test)
  target_compile_definitions(${name} PRIVATE
      TMC_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data"
      TMC_TEST_REF="${CMAKE_CURRENT_SOURCE_DIR}/ref"
      TMC_EXE="${CMAKE_EXECUTABLE_SUFFIX}")
  if(A_PRELUDE)
    target_compile_options(${name} PRIVATE
        -include ${CMAKE_SOURCE_DIR}/src/compat/include/tmc_win_prelude.h)
  endif()
  if(WIN32)     # байтовые строки — UTF-8, как в самих программах
    target_sources(${name} PRIVATE $<TARGET_OBJECTS:tmc_test_manifest>)
  endif()
  add_dependencies(tmc_tests ${name})
  # Журнал — в файл: в перенаправленный вывод Qt Test под Windows не пишет. Сбои показывает test_win.sh.
  # Своя папка настроек: проверки и запущенные ими программы не трогают профиль пользователя.
  set(profile ${CMAKE_CURRENT_BINARY_DIR}/profile/${name})
  file(MAKE_DIRECTORY ${profile})
  add_test(NAME ${name} COMMAND ${name} -o ${CMAKE_CURRENT_BINARY_DIR}/${name}.log,txt)
  set_tests_properties(${name} PROPERTIES TIMEOUT 180
      ENVIRONMENT "APPDATA=${profile};XDG_CONFIG_HOME=${profile};QT_QPA_PLATFORM=offscreen;QT_PLUGIN_PATH=${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
endfunction()

tmc_add_test(tst_phasetools FILES tst_phasetools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_plotwidget FILES tst_plotwidget.cpp LIBS tmc_viewer_ui)
tmc_add_test(tst_colorscale FILES tst_colorscale.cpp LIBS tmc_viewer_ui)
tmc_add_test(tst_fullscreen FILES tst_fullscreen.cpp LIBS tmc_viewer_ui)
tmc_add_test(tst_smithtools FILES tst_smithtools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_matchtools FILES tst_matchtools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_twoport FILES tst_twoport.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_lobetools FILES tst_lobetools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_markertools FILES tst_markertools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_spectrumtools FILES tst_spectrumtools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_timefreqtools FILES tst_timefreqtools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_echotools FILES tst_echotools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_tdrtools FILES tst_tdrtools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_curvelabel FILES tst_curvelabel.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_sensortools FILES tst_sensortools.cpp LIBS tmc_viewer_math Qt6::Core)
tmc_add_test(tst_fartools FILES tst_fartools.cpp LIBS tmc_viewer_math Qt6::Core)
# Кнопки ядра: какая программа просмотра откроется при испорченных или чужих настройках.
tmc_add_test(tst_viewerpath FILES tst_viewerpath.cpp LIBS Qt6::Core)
target_include_directories(tst_viewerpath PRIVATE ${CMAKE_SOURCE_DIR}/src/kernels/qt_common)
# Окно «Ошибка» ядра: пояснение есть у каждого сообщения, место в задании находится верно.
set(KERNEL_QT ${CMAKE_SOURCE_DIR}/src/kernels/qt_common)
tmc_add_test(tst_errorhelp FILES tst_errorhelp.cpp ${KERNEL_QT}/errorhelp.cpp ${KERNEL_QT}/errorhelp_table.cpp LIBS tpl_model tmc_i18n Qt6::Core)
target_include_directories(tst_errorhelp PRIVATE ${KERNEL_QT})
target_compile_definitions(tst_errorhelp PRIVATE TMC_SRC="${CMAKE_SOURCE_DIR}/src")
# Проверка всего задания: все ошибки сразу, по одной на строку; на верных заданиях молчит.
tmc_add_test(tst_taskcheck PRELUDE FILES tst_taskcheck.cpp ${KERNEL_QT}/errorhelp.cpp ${KERNEL_QT}/errorhelp_table.cpp
    LIBS -Wl,--start-group ${TMC_MATH_LIBS} planarrt_h_ttos -Wl,--end-group tmc_compat tpl_model tmc_i18n Qt6::Core)
target_include_directories(tst_taskcheck PRIVATE ${KERNEL_QT})
# Диаграмма направленности в ядрах: много частот в потоках — то же, что отдельный расчёт каждой частоты.
tmc_add_test(tst_dnaccum PRELUDE FILES tst_dnaccum.cpp
    LIBS -Wl,--start-group ${TMC_MATH_LIBS} -Wl,--end-group tmc_compat Qt6::Core)
# Вьюверы: ошибка в подписи кривой, файл, брошенный в окно.
tmc_add_test(tst_curveerror FILES tst_curveerror.cpp LIBS tmc_viewer_ui)
target_compile_definitions(tst_curveerror PRIVATE TMC_SRC="${CMAKE_SOURCE_DIR}/src")
tmc_add_test(tst_filedrop FILES tst_filedrop.cpp LIBS tmc_ui_base)
# Светлое и тёмное оформление: у каждого цвета есть пара, окна перекрашиваются в обе стороны.
tmc_add_test(tst_skin FILES tst_skin.cpp LIBS tmc_ui_base)
target_compile_definitions(tst_skin PRIVATE TMC_SRC="${CMAKE_SOURCE_DIR}/src")
# Стандарт кодировок и чисел: поля чисел, исходники, манифест программ.
tmc_add_test(tst_numberinput FILES tst_numberinput.cpp LIBS tmc_ui_base)
tmc_add_test(tst_standard FILES tst_standard.cpp LIBS Qt6::Core)
target_compile_definitions(tst_standard PRIVATE TMC_ROOT="${CMAKE_SOURCE_DIR}" TMC_KERNEL_DIR="${TMC_TEST_BIN}")
tmc_add_test(tst_translations FILES tst_translations.cpp LIBS Qt6::Core)
# TPL Designer: проверка задания до запуска (ROADMAP 5.3) — точность сетки, стенка у входа, память карты.
tmc_add_test(tst_tpldesigner FILES tst_tpldesigner.cpp LIBS tpl_core Qt6::Core)
# Датчики на чертеже: холст и панель свойств берутся исходниками — библиотеки у интерфейса нет.
set(TPL_GUI ${CMAKE_SOURCE_DIR}/src/tpl_designer/src/gui)
tmc_add_test(tst_tplcanvas FILES tst_tplcanvas.cpp ${TPL_GUI}/geometryview.cpp ${TPL_GUI}/propertypanel.cpp ${TPL_GUI}/profiledialog.cpp
    ${TPL_GUI}/epstabledialog.cpp ${TPL_GUI}/settings.cpp ${TPL_GUI}/dtheme.cpp ${TPL_GUI}/signalpreview.cpp
    ${TPL_GUI}/signalgallery.cpp ${TPL_GUI}/portdialog.cpp ${TPL_GUI}/spinkeep.h LIBS tpl_core tmc_ui_base tmc_compute Qt6::Widgets)
target_include_directories(tst_tplcanvas PRIVATE ${TPL_GUI})
# Плазма: столкновения, eps X-волны, tg d, калькулятор среды.
tmc_add_test(tst_plasma FILES tst_plasma.cpp ${TPL_GUI}/calculatordialog.cpp ${TPL_GUI}/plasmabandstrip.cpp
    ${TPL_GUI}/profiledialog.cpp ${TPL_GUI}/dtheme.cpp LIBS tpl_core tmc_ui_base Qt6::Widgets)
target_include_directories(tst_plasma PRIVATE ${TPL_GUI})
# Эталон «слоистый слой» и сверка с ядрами H и X, собранными build_win.sh.
tmc_add_test(tst_power PRELUDE FILES tst_power.cpp ${TPL_GUI}/seriesdialog.cpp LIBS tmcgrout_gui tpl_core Qt6::Widgets)
target_include_directories(tst_power PRIVATE ${TPL_GUI})
target_compile_definitions(tst_power PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
tmc_add_test(tst_slab PRELUDE FILES tst_slab.cpp LIBS tmcgrout_gui tpl_core)
target_compile_definitions(tst_slab PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
# Порт для набора частот: настоящие ядра.
tmc_add_test(tst_muxport FILES tst_muxport.cpp)
target_compile_definitions(tst_muxport PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
# Окно TPL Designer целиком, без main.cpp: смена ядра щелчком.
file(GLOB TPL_WINDOW ${TPL_GUI}/*.cpp)
list(REMOVE_ITEM TPL_WINDOW ${TPL_GUI}/main.cpp)
tmc_add_test(tst_tplwindow FILES tst_tplwindow.cpp ${TPL_WINDOW} ${TPL_GUI}/resources.qrc LIBS tpl_core tmc_viewer_ui tmc_ui_base tmc_kernel_link tmc_compute Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets)
target_include_directories(tst_tplwindow PRIVATE ${TPL_GUI} ${TPL_GUI}/../core)
if(WIN32)     # DLL OpenCASCADE (срезы 3D-моделей) лежат рядом с программами
  set_property(TEST tst_tplwindow PROPERTY ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${TMC_TEST_BIN}")
endif()
# Перевод задания H <-> X: чертёж и настоящие ядра.
tmc_add_test(tst_modeswitch PRELUDE FILES tst_modeswitch.cpp LIBS tmcgrout_gui tpl_core)
target_compile_definitions(tst_modeswitch PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
# Идеальный поглотитель: слой на сетке и настоящие ядра против большой области.
tmc_add_test(tst_ideal FILES tst_ideal.cpp)
target_include_directories(tst_ideal PRIVATE "${CMAKE_SOURCE_DIR}/src/Include")
target_compile_definitions(tst_ideal PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
# Сложение импульсов нескольких входов в точке: расчёт задержек и окно.
tmc_add_test(tst_focus FILES tst_focus.cpp ${TPL_GUI}/focuswindow.cpp ${TPL_GUI}/kernelrun.cpp
    LIBS tpl_core tmc_viewer_ui tmc_kernel_link Qt6::Widgets)
target_include_directories(tst_focus PRIVATE ${TPL_GUI})
# Проверка суммы настоящим ядром: программа пакета, собранная build_win.sh.
target_compile_definitions(tst_focus PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
target_compile_definitions(tst_translations PRIVATE
    TMC_UI_STRINGS="${CMAKE_SOURCE_DIR}/src/resources/i18n/ui_strings.tsv"
    TMC_PACKAGE_VERSION="${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
tmc_add_test(tst_smithwindow FILES tst_smithwindow.cpp LIBS tmc_viewer_ui)
tmc_add_test(tst_polarwindow FILES tst_polarwindow.cpp LIBS tmc_viewer_ui)
tmc_add_test(tst_smatrix PRELUDE FILES tst_smatrix.cpp LIBS ${TMC_MATH_LINK} tmc_platform Qt6::Core)
# Список частот любой длины и S-матрица по частям — настоящими ядрами.
tmc_add_test(tst_freqlist PRELUDE FILES tst_freqlist.cpp LIBS ${TMC_MATH_LINK} tmc_platform Qt6::Core)
target_compile_definitions(tst_freqlist PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
tmc_add_test(tst_tmcgrout PRELUDE FILES tst_tmcgrout.cpp LIBS tmcgrout_gui)
tmc_add_test(tst_tmcros PRELUDE FILES tst_tmcros.cpp LIBS tmcros_gui tpl_core)
target_compile_definitions(tst_tmcros PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
tmc_add_test(tst_tmc_dn PRELUDE FILES tst_tmc_dn.cpp LIBS tmc_dn_gui)
tmc_add_test(tst_fieldtools FILES tst_fieldtools.cpp LIBS fieldview_app)
tmc_add_test(tst_fieldview FILES tst_fieldview.cpp LIBS fieldview_app)
tmc_add_test(tst_medium FILES tst_medium.cpp LIBS fieldview_app)
target_compile_definitions(tst_medium PRIVATE TMC_KERNEL_DIR="${TMC_TEST_BIN}")
# Картинка строится видеокартой (или программным WARP), без экрана Qt её не даёт.
foreach(name tst_fieldview tst_medium)
  set_tests_properties(${name} PROPERTIES
      ENVIRONMENT "APPDATA=${CMAKE_CURRENT_BINARY_DIR}/profile/${name};XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/profile/${name};QT_PLUGIN_PATH=${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
endforeach()
