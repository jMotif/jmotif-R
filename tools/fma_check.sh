#!/usr/bin/env bash
# Fails if the compiled package contains a fused multiply-add (FMA) instruction.
#
# jmotif's distances must round as jmotif-sax (Java) does, one rounding per multiply and per add.
# Compilers that contract a + b*c into one FMA change the last bit, and near-tied discords then
# move. The guard is `#pragma GCC optimize ("fp-contract=off")` and `#pragma clang fp
# contract(off)` in inst/include/jmotif.h, active only when src/Makevars defines
# JMOTIF_BUILDING, plus one product per statement in the sources. A source file that does not
# include jmotif.h, or a Makevars without the define, would be fused again on gcc without
# warning; this check catches that.
#
# First a probe: the same compiler and flags must fuse `a + b * c` in a scratch file, or the
# check cannot see contraction on this machine and stops with status 2. On arm64 with gcc
# (CI: ubuntu-24.04-arm) the probe fuses by default. On x86-64, gcc fuses only with FMA enabled;
# to run the check there, pass flags such as
#   FMA_CHECK_CXXFLAGS="-mfma --param=avoid-fma-max-bits=0" tools/fma_check.sh
#
# Usage: tools/fma_check.sh [LIBDIR]   (run from the package root; installs into LIBDIR, by
# default into a temporary directory that is removed on exit)
# The package is built from an `R CMD build` tarball in that temporary directory, so no object
# files compiled with the extra flags are left in src/ for a later build to reuse.
# Exit: 0 no FMA in the package, 1 FMA found, 2 the check cannot run here.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
lib=${1:-$tmp/lib}
mkdir -p "$lib"
extra=${FMA_CHECK_CXXFLAGS:-}
cxx=$(R CMD config CXX)
cxxflags="$(R CMD config CXXFLAGS) $extra"
# FMA mnemonics: arm64 fmadd fmsub fnmadd fnmsub fmla fmls; x86-64 vfmadd/vfmsub/vfnmadd/vfnmsub...
fma='[[:space:]](fn?m(add|sub)|fml[as]|vfn?m(add|sub)[0-9a-z]*)[[:space:]]'

echo "machine: $(uname -m); compiler: $($cxx --version | head -1); extra flags: ${extra:-none}"

printf 'double probe(double a, double b, double c) { return a + b * c; }\n' > "$tmp/probe.cpp"
# shellcheck disable=SC2086  # CXX and CXXFLAGS are word lists
$cxx $cxxflags -fPIC -c "$tmp/probe.cpp" -o "$tmp/probe.o"
n_probe=$(objdump -d "$tmp/probe.o" | grep -cE "$fma" || true)
if [ "$n_probe" -lt 1 ]; then
  echo "cannot check: this compiler and these flags do not fuse a + b*c (probe has no FMA)"
  exit 2
fi
echo "probe: $n_probe FMA instruction(s), so the check can see contraction"

: > "$tmp/Makevars"
if [ -n "$extra" ]; then
  for v in CXXFLAGS CXX11FLAGS CXX14FLAGS CXX17FLAGS CXX20FLAGS; do echo "$v += $extra" >> "$tmp/Makevars"; done
fi
pkg=$(pwd)
(cd "$tmp" && R CMD build --no-build-vignettes --no-manual "$pkg") > "$tmp/build.log" 2>&1 \
  || { cat "$tmp/build.log"; echo "build failed"; exit 2; }
tarball=$(ls "$tmp"/jmotif_*.tar.gz)
R_MAKEVARS_USER="$tmp/Makevars" R CMD INSTALL --no-test-load -l "$lib" "$tarball" > "$tmp/install.log" 2>&1 \
  || { cat "$tmp/install.log"; echo "build failed"; exit 2; }

objdump -d -C --no-show-raw-insn "$lib/jmotif/libs/jmotif.so" > "$tmp/dis.txt"
n=$(grep -cE "$fma" "$tmp/dis.txt" || true)
if [ "$n" -gt 0 ]; then
  echo "FAIL: $n FMA instruction(s) in jmotif.so, by function:"
  awk -v re="$fma" '/^[0-9a-f]+ <.*>:$/ {f = $0; next} $0 ~ re {c[f]++}
       END {for (k in c) printf "%6d  %s\n", c[k], k}' "$tmp/dis.txt" | sort -rn
  echo "src/Makevars must define JMOTIF_BUILDING, every file in src/ must include jmotif.h first,"
  echo "and each product must be its own statement."
  exit 1
fi
echo "OK: no FMA instruction in jmotif.so"
