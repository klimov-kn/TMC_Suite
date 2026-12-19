#!/bin/sh
# Сборка и запуск проверок (tests/): build/test_win.sh [аргументы ctest].
# Отдельная папка сборки build/obj_tests: dist и build/obj не меняются. Лог — build/test-win.log.
export PATH="/c/Qt/Tools/mingw1310_64/bin:/c/Qt/6.11.3/mingw_64/bin:/c/Qt/Tools/CMake_64/bin:/c/Qt/Tools/Ninja:$PATH"
cd "$(dirname "$0")/.."
OCCT="${OCCT_DIR:-$(sed -n 's/^OpenCASCADE_DIR:[A-Z]*=//p' build/obj/CMakeCache.txt 2>/dev/null)}"
cmake -S . -B build/obj_tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DTMC_BUILD_TESTS=ON \
  -DCMAKE_PREFIX_PATH=C:/Qt/6.11.3/mingw_64 -DCMAKE_CXX_COMPILER=g++ \
  "-DTMC_OUT=$(pwd -W)/build/obj_tests/out" "-DOpenCASCADE_DIR=$OCCT" > build/test-win.log 2>&1 \
  || { tail -30 build/test-win.log; exit 1; }
cmake --build build/obj_tests -j "${TMC_JOBS:-8}" --target tmc_tests >> build/test-win.log 2>&1 \
  || { grep -nE "error|FAILED|undefined reference|cannot" build/test-win.log | head -40; exit 1; }
grep -n "warning:" build/test-win.log
rm -f build/obj_tests/tests/tst_*.log
ctest --test-dir build/obj_tests "$@"
rc=$?
grep -hA3 "^FAIL!\|^QFATAL" build/obj_tests/tests/tst_*.log
cat build/obj_tests/tests/tst_*.log | awk '/^Totals:/ {p+=$2; f+=$4} END {print "Проверок: пройдено " p ", не пройдено " f}'
exit $rc
