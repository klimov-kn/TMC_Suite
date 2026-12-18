#!/bin/sh
# TMC Suite: расчёт всех заданий комплекта (Linux, macOS) / computes every task of the kit.
#
#   sh run_all.sh               весь комплект / the whole kit
#   sh run_all.sh plane         только задания, в пути которых есть "plane" / only tasks whose path contains "plane"
#   sh run_all.sh --cpu         без видеокарты / without the graphics card
#   sh run_all.sh --force       пересчитать и готовые / recompute finished tasks as well
#   sh run_all.sh --bin DIR     папка с программами / folder with the programs
#
# Готовые задания пропускаются: прерванный расчёт продолжается с места остановки.
# Finished tasks are skipped: an interrupted run continues from where it stopped.
here=$(cd "$(dirname "$0")" && pwd)
log="$here/run_log.csv"
out="$here/kernel_output.txt"
only= ; gpu=GPU ; force= ; bin=
while [ $# -gt 0 ]; do
    case "$1" in
        --cpu) gpu=CPU ;;
        --force) force=1 ;;
        --bin) shift; bin=$1 ;;
        *) only=$1 ;;
    esac
    shift
done

# Ядро H или X: программа с окном (planarrt_*), пакет macOS или консольная версия Linux (tmc_rt*)
find_kernel() {
    for d in "$bin" "$TMC_SUITE_DIR" '@BIN@' /opt/tmc-suite/bin /usr/local/bin /usr/bin /Applications "/Applications/TMC Suite"; do
        [ -n "$d" ] || continue
        for n in "planarrt_$1" "PlanarRT_$2.app/Contents/MacOS/PlanarRT_$2" "tmc_rt$1"; do
            if [ -x "$d/$n" ]; then printf '%s\n' "$d/$n"; return 0; fi
        done
    done
    command -v "planarrt_$1" || command -v "tmc_rt$1"
}
kh=$(find_kernel h H); kx=$(find_kernel x X)
if [ -z "$kh" ] || [ -z "$kx" ]; then
    echo 'Не найдены ядра planarrt_h и planarrt_x. Укажите папку: sh run_all.sh --bin ПАПКА'
    echo 'Kernels planarrt_h and planarrt_x not found. Give their folder: sh run_all.sh --bin DIR'
    exit 1
fi
# Без окон там, где экрана нет / without windows where there is no display
if [ "$(uname)" != Darwin ] && [ -z "$DISPLAY$WAYLAND_DISPLAY" ]; then QT_QPA_PLATFORM=offscreen; export QT_QPA_PLATFORM; fi

[ -f "$log" ] || : > "$log"
total=$(grep -v '^#' "$here/tasks.txt" | cut -d';' -f2 | grep -cF -- "$only")
if [ "$total" = 0 ]; then echo "Нет заданий / no tasks: $only"; exit 1; fi
i=0; bad=0; t00=$(date +%s)
while IFS= read -r line <&3; do
    case "$line" in ''|'#'*) continue ;; esac
    kernel=${line%%;*}; rest=${line#*;}; task=${rest%%;*}; sfiles=${rest#"$task"}
    case "$task" in *"$only"*) ;; *) continue ;; esac
    i=$((i + 1))
    if [ -z "$force" ] && grep -qF -- "$task;0;" "$log"; then continue; fi
    wd=$(dirname "$here/$task")
    # Ядро дописывает .s, поэтому прежний файл удаляется / the kernel appends to .s files
    oldifs=$IFS; IFS=';'
    for s in $sfiles; do [ -n "$s" ] && rm -f "$wd/$s"; done
    IFS=$oldifs
    if [ "$kernel" = X ]; then k=$kx; else k=$kh; fi
    case "$k" in */tmc_rt?) p=- ;; *) p=/ ;; esac
    printf '[%s/%s] %s ... ' "$i" "$total" "$task"
    t0=$(date +%s)
    ( cd "$wd" && "$k" "$(basename "$task")" "${p}Arb" "${p}$gpu" > "$out" 2>&1 )
    c=$?
    sec=$(( $(date +%s) - t0 ))
    printf '%s;%s;%s\n' "$task" "$c" "$sec" >> "$log"
    if [ "$c" = 0 ]; then echo "$sec s"; else bad=$((bad + 1)); echo "ОШИБКА / ERROR, code $c"; grep -a ERROR "$out" | sed 's/^/    /'; fi
done 3< "$here/tasks.txt"
rm -f "$out"
echo "Готово / done: $(( ($(date +%s) - t00) / 60 )) min, ошибок / errors: $bad"
[ "$bad" = 0 ] || exit 2
