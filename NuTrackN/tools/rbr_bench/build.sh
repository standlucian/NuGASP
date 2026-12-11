#!/bin/bash
# Builds the headless Run-by-Run benchmark/regression tools against the current NuTrackN object files.
# Run `make` in NuTrackN/ first. Usage: tools/rbr_bench/build.sh [output-dir]   (default: /tmp/rbr_bench)
#
#   rbr_bench <runDir> <prefix> <peaks.dat> <dump.txt> [expectedFwhmCh=3.5] [quadratic=0]
#       Runs Pass 1 + Pass 2 with GUI-default settings (det 0-24, 64k int32, 1.0 keV/ch) and dumps every
#       result at full precision. Set NUTRACKN_RBR_TIMING=1 for per-stage timings.
#   snip_test
#       Checks computeSnipContinuum(limit) is bit-identical to the full computation below the limit.
#   gui_test <runDir> <peaks.dat>   (run with QT_QPA_PLATFORM=offscreen)
#       Drives the real Run-by-Run dialog: full Pass 1 with GUI-thread refits, Pass 2 with an intervention
#       dialog opened mid-batch, cancel + Pass 2 on the partial result, single-thread status text.
#   Environment: NUTRACKN_RBR_THREADS=n forces the worker count; RBR_BENCH_CANCEL_AFTER=N cancels rbr_bench's
#   Pass 1 after N runs (add RBR_BENCH_PASS2_AFTER_CANCEL=1 to then run Pass 2 on the partial result).
#
# Reference build of an older engine (for bit-exact before/after comparisons): see ROADMAP_RBR_PERFORMANCE.md.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
NT="$(cd "$HERE/../.." && pwd)"
OUT="${1:-/tmp/rbr_bench}"
mkdir -p "$OUT"
ROOTCFG="$(command -v root-config || echo "$HOME/root/bin/root-config")"
QT_INC=/usr/include/x86_64-linux-gnu/qt5
FLAGS="-O2 -std=gnu++17 -fPIC -D_REENTRANT -DQT_NO_DEBUG -DQT_WIDGETS_LIB -DQT_GUI_LIB -DQT_CORE_LIB \
 -I$($ROOTCFG --incdir) -I$NT/Include -I$QT_INC -I$QT_INC/QtWidgets -I$QT_INC/QtGui -I$QT_INC/QtCore"
LIBS="-L$($ROOTCFG --libdir) -Wl,-rpath,$($ROOTCFG --libdir) -lCore -lRIO -lHist -lGraf -lGpad -lRint -lPostscript \
 -lMatrix -lGui -lMathCore -lSpectrum -lssh2 -lpthread -lQt5Widgets -lQt5Gui -lQt5Core -lGL"
OBJS=$(ls "$NT"/*.o | grep -v '/main\.o$')
for tool in rbr_bench snip_test gui_test; do
    g++-14 $FLAGS "$HERE/$tool.cxx" -o "$OUT/$tool" $OBJS $LIBS
done
echo "Built $OUT/rbr_bench, $OUT/snip_test and $OUT/gui_test"
