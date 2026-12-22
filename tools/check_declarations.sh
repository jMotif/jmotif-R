#!/usr/bin/env bash
# Checks that the internal headers src/jmotif.h and src/jmotif_types.h agree with the
# definitions in src/ (issue #78):
#  1. every non-static function that a .cpp file in src/ defines is declared before, with
#     the same signature (gcc -Wmissing-declarations, as errors; gcc accepts a declaration
#     anywhere before the definition, in a header or in the .cpp file);
#  2. every function and member function that the two headers declare has a definition:
#     one translation unit that includes the headers and every .cpp file of src/ is dumped
#     by gcc (-fdump-lang-raw), and a declaration from the headers whose body stays
#     undefined there is reported. A canary, one declaration without a definition in a
#     scratch header, must be reported too, and the step fails when it is not or when the
#     dump shows no declaration from the headers: a change of the dump format cannot pass.
# RcppExports.cpp is generated and declares the exported functions itself, so it is left out.
# Needs gcc: clang has no -fdump-lang-raw, and its -Wmissing-declarations is another warning.
# Tested with gcc 13.3 (Ubuntu 24.04) and Homebrew g++-16 (macOS arm64).
#
# Usage: tools/check_declarations.sh   (from the package root; needs g++ that is gcc, python3,
# R, Rcpp)
# Exit: 0 the headers and the sources agree, 1 they do not, 2 g++ is not gcc.
set -euo pipefail
pkg=$(pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
rcpp=$(Rscript -e 'cat(system.file("include", package = "Rcpp"))')
flags="-std=gnu++17 $(R CMD config --cppflags) -I$rcpp -I$pkg/src"
status=0
case $(g++ -dM -E -x c++ /dev/null) in
  *__clang__*)
    echo "g++ is clang here; this check needs gcc (such as Homebrew g++-16, first on PATH as g++)"
    exit 2 ;;
esac

echo "1. definitions without a matching declaration"
for f in "$pkg"/src/*.cpp; do
  case $f in *RcppExports.cpp) continue ;; esac
  # shellcheck disable=SC2086  # flags is a word list
  if ! g++ $flags -fsyntax-only -Werror=missing-declarations "$f" 2> "$tmp/err.txt"; then
    grep -E "error" "$tmp/err.txt" || cat "$tmp/err.txt"
    status=1
  fi
done

echo "2. declarations in src/jmotif.h or src/jmotif_types.h without a definition in src/"
echo "int jmotif_check_canary(int x);" > "$tmp/canary.h"
{
  echo "#include \"canary.h\""
  echo "#include \"jmotif_types.h\""
  for f in "$pkg"/src/*.cpp; do
    case $f in *RcppExports.cpp) continue ;; esac
    echo "#include \"$f\""
  done
} > "$tmp/all.cpp"
# In all.cpp the .cpp files count as headers, so gcc warns (-Wsubobject-linkage) about their
# types that use a type of internal linkage; in their own translation units that is fine.
# shellcheck disable=SC2086
(cd "$tmp" && g++ $flags -fsyntax-only -Wno-subobject-linkage -fdump-lang-raw=all.raw all.cpp)
python3 - "$tmp/all.raw" <<'EOF' || status=1
import re, sys
names, decls, node = {}, [], None
def flush(n):
    if n and n[1] == "function_decl":
        decls.append(n)
for line in open(sys.argv[1], errors="replace"):
    m = re.match(r"@(\d+)\s+(\w+)\s+(.*)", line)
    if m:
        flush(node)
        node = [m.group(1), m.group(2), m.group(3)]
        if m.group(2) == "identifier_node":
            s = re.search(r"strg: (\S+)", m.group(3))
            if s:
                names[m.group(1)] = s.group(1)
    elif node:
        node[2] += " " + line.strip()
flush(node)
# a constructor or destructor is defined if one of its clones (orig: @id) has a body
cloned = set()
for _, _, text in decls:
    o = re.search(r"orig: @(\d+)", text)
    if o and re.search(r"body: @", text):
        cloned.add(o.group(1))
headers = ("jmotif.h", "jmotif_types.h")
bad, seen, canary = [], 0, False
for nid, _, text in decls:
    src = re.search(r"srcp: (\S+):(\d+)", text)
    if not src or not src.group(1).endswith(headers + ("canary.h",)):
        continue
    undefined = "body: undefined" in text and "note: artificial" not in text and nid not in cloned
    if src.group(1).endswith("canary.h"):
        canary = canary or undefined
        continue
    seen += 1
    if undefined:
        name = re.search(r"name: @(\d+)", text)
        name = names.get(name.group(1), "?") if name else "?"
        bad.append((src.group(1).split("/")[-1], int(src.group(2)), name))
for f, line, name in sorted(set(bad)):
    print("  %s:%d %s" % (f, line, name))
print("  %d function declarations from the headers in the dump" % seen)
if seen == 0 or not canary:
    print("  canary or headers not found: the dump format is not the one this script reads")
sys.exit(1 if bad or seen == 0 or not canary else 0)
EOF

if [ "$status" -eq 0 ]; then
  echo "OK: src/jmotif.h, src/jmotif_types.h and src/ agree"
else
  echo "FAIL"
fi
exit "$status"
