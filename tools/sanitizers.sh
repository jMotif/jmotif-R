#!/usr/bin/env bash
# Build jmotif with AddressSanitizer and UndefinedBehaviorSanitizer and run the testthat suite.
# Fails on a test failure or on any sanitizer report. Used by .github/workflows/sanitizers.yml;
# runs the same way locally (Linux, gcc):
#
#   tools/sanitizers.sh /tmp/rlib-san
#
# The argument is an empty or scratch library to install the instrumented build into; testthat
# and Rcpp must be on R's library path (R_LIBS_USER or R_LIBS). The build runs in a copy of the
# package in a temporary folder, so no instrumented object is left in src/; the folder is
# removed on exit.
set -euo pipefail

lib=${1:?usage: tools/sanitizers.sh <library-dir>}
pkg=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$lib"
work=$(mktemp -d)
cleanup() {
  echo "removing $work"
  rm -rf "${work:?}"
}
trap cleanup EXIT
# a copy of the package without its compiled objects
mkdir "$work/jmotif"
(cd "$pkg" && tar --exclude=.git --exclude='src/*.o' --exclude='src/*.so' --exclude='src/*.dll' -cf - .) |
  (cd "$work/jmotif" && tar -xf -)

# R_MAKEVARS_USER replaces ~/.R/Makevars for this build only. -fno-sanitize-recover makes UBSan
# stop at its first report instead of printing and continuing.
san="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g -O1"
cat > "$work/Makevars" <<EOF
CXXFLAGS = $san
CXX11FLAGS = $san
CXX14FLAGS = $san
CXX17FLAGS = $san
CXX20FLAGS = $san
CFLAGS = $san
LDFLAGS = -fsanitize=address,undefined
EOF
R_MAKEVARS_USER="$work/Makevars" R CMD INSTALL --preclean --no-test-load -l "$lib" "$work/jmotif"

# An uninstrumented build would pass silently; make sure the flags reached the compiler.
nm -D "$lib/jmotif/libs/jmotif.so" > "$work/symbols"
for sym in __asan_report_load __ubsan_handle; do
  echo "$sym symbols: $(grep -c "$sym" "$work/symbols" || true)"
  grep -q "$sym" "$work/symbols" || { echo "::error::jmotif.so has no $sym symbols"; exit 1; }
done

# R itself is not instrumented, so the ASan runtime must be loaded first. R leaks by design.
export LD_PRELOAD
LD_PRELOAD=$(gcc -print-file-name=libasan.so)
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1
export UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1

status=0
(cd "$pkg/tests/testthat" && Rscript -e "
  .libPaths(c('$lib', .libPaths()))
  testthat::test_dir('.', package = 'jmotif', load_package = 'installed', stop_on_failure = TRUE)
") 2>&1 | tee "$work/tests.log" || status=$?
unset LD_PRELOAD

if grep -qE "ERROR: AddressSanitizer|runtime error:" "$work/tests.log"; then
  echo "::error::sanitizer report in the test run (first lines above)"
  grep -m 1 -A 15 -E "ERROR: AddressSanitizer|runtime error:" "$work/tests.log"
  exit 1
fi
exit "$status"
