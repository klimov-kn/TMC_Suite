# Общие средства вьюверов: операции с фазой и другие вычисления над уже загруженными данными.
# Без Qt и без слоя MFC — проверяются отдельно (tests/).
add_library(tmc_viewer_math STATIC
    phasetools.cpp)
target_include_directories(tmc_viewer_math PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(tmc_viewer_math PRIVATE -Wall -Wextra)
