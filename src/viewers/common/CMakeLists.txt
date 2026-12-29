# Общие средства вьюверов: вычисления над уже загруженными данными и окна для их показа.

# Операции с фазой. Без Qt и без слоя MFC — проверяются отдельно (tests/).
add_library(tmc_viewer_math STATIC
    phasetools.cpp
    graphfit.cpp
    smithtools.cpp
    matchtools.cpp
    twoport.cpp
    lobetools.cpp
    markertools.cpp
    spectrumtools.cpp
    echotools.cpp
    timefreqtools.cpp
    sensortools.cpp
    tdrtools.cpp
    curvelabel.cpp
    fartools.cpp
    slabtools.cpp)
target_include_directories(tmc_viewer_math PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(tmc_viewer_math PRIVATE -Wall -Wextra)

# Окна с графиком: разность фаз и другие дополнительные окна; слежение за расчётом.
if(TMC_BUILD_GUI)
  find_package(Qt6 REQUIRED COMPONENTS Svg)   # запись рисунков в SVG
  add_library(tmc_viewer_ui STATIC
      chartwidget.cpp
      chartsettings.cpp
      chartexport.cpp
      plotwidget.cpp
      curvewindow.cpp
      roundwidget.cpp
      smithwidget.cpp
      polarwidget.cpp
      roundwindow.cpp
      smithwindow.cpp
      polarwindow.cpp
      matchwindow.cpp
      elementwindows.cpp
      networkwindow.cpp
      spectrumwindow.cpp
      spectrogramwindow.cpp
      sensorfiles.cpp
      sensorwindow.cpp
      pulsewindow.cpp
      tdrwindow.cpp
      faultwindow.cpp
      curvename.cpp
      axisnames.cpp
      taskinfo.cpp
      slabtask.cpp
      radiation.cpp
      referencewindow.cpp
      balancewindow.cpp
      familywindow.cpp
      mapwidget.cpp
      arcwindow.cpp
      graphmarkers.cpp
      viewportpanel.cpp
      liverefresh.cpp
      missingnote.cpp
      curveerror.cpp
      curveerrors.cpp
      autofit.cpp)
  target_link_libraries(tmc_viewer_ui PUBLIC tmc_viewer_math tmc_ui_base tmc_i18n tpl_model Qt6::Widgets Qt6::PrintSupport Qt6::Svg)
  target_compile_options(tmc_viewer_ui PRIVATE -Wall -Wextra)
endif()
