#!/usr/bin/env bash
# Checks that the internal headers src/jmotif.h and src/jmotif_types.h agree with the
# definitions in src/ (issues #78 and #84).
# Internal headers may not declare a variable without an initializer at namespace scope.
#  1. Compile each source except RcppExports.cpp with -Werror=missing-declarations.
#     GCC accepts a prior declaration in the same source and skips inline functions.
#  2. Only if step 1 passes, compare GCC's raw dumps of the headers alone and the
#     headers with all sources, including RcppExports.cpp. Reject namespace-scope
#     header variables without an initializer and functions left undefined in the
#     combined dump.
#     Count external non-member definitions and header declarations by name, so
#     extra overloads are detected even with inline or source-only declarations.
#     Skip templates and compiler-generated nodes. A variable in the first
#     dump and an undefined function in the second serve as canaries. Both must
#     be detected along with real header declarations to guard against dump changes.
# Needs gcc: clang has no -fdump-lang-raw, and its -Wmissing-declarations differs.
# Tested with GCC 13 on Linux.
#
# Usage: tools/check_declarations.sh   (from the package root, with g++, python3, R, Rcpp)
# Exit: 0 the headers and sources agree, 1 a mismatch or compilation error,
#       2 a broken setup (including clang) or unreadable dump format.
set -euo pipefail
if ! command -v python3 >/dev/null; then
  echo "python3 not found" >&2
  exit 2
fi
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT
rcpp=$(Rscript -e 'cat(system.file("include", package = "Rcpp"))') || exit 2
if [[ ! -d "$rcpp" ]]; then
  echo "Rcpp include directory not found" >&2
  exit 2
fi
compiler=$(g++ -dM -E -x c++ /dev/null) || exit 2
case $compiler in
  *__clang__*)
    echo "g++ is clang here; this check needs gcc (such as Homebrew g++-16, first on PATH as g++)"
    exit 2 ;;
esac
rinclude=$(Rscript -e 'cat(R.home("include"))') || exit 2
cxx=$(R CMD config CXX) || exit 2
flags=(-I"$rinclude" -I"$rcpp" -I"$PWD/src" -fsyntax-only)
read -r -a options <<< "$cxx"
for flag in "${options[@]}"; do
  if [[ $flag == -std=* ]]; then flags+=("$flag"); fi
done

echo "1. definitions without a matching declaration"
status=0
for f in src/*.cpp; do
  # The generated C wrappers need no declaration in jmotif.h.
  if [[ $f == src/RcppExports.cpp ]]; then continue; fi
  if ! g++ "${flags[@]}" -Werror=missing-declarations "$f" 2> "$tmp/err.txt"; then
    grep -E "error" "$tmp/err.txt" || cat "$tmp/err.txt"
    status=1
  fi
done
# GCC identifies the exact overload. Do not follow up with a name-count
# diagnostic that could point at a different overload.
if (( status )); then echo "FAIL"; exit 1; fi

echo "2. declarations in the headers and RcppExports.cpp against definitions in src/"
echo 'int jmotif_check_canary(int);' > "$tmp/canary.h"
echo 'extern int jmotif_variable_canary;' >> "$tmp/canary.h"
printf '#include "canary.h"\n#include "jmotif_types.h"\n' > "$tmp/headers.cpp"
cp "$tmp/headers.cpp" "$tmp/all.cpp"
for f in src/*.cpp; do
  echo "#include \"${f##*/}\"" >> "$tmp/all.cpp"
done
# Including the sources as headers can trigger -Wsubobject-linkage for types
# that use a type of internal linkage. In their own translation units that is fine.
for unit in headers all; do
  g++ "${flags[@]}" -Wno-subobject-linkage "-fdump-lang-raw=$tmp/$unit.raw" "$tmp/$unit.cpp"
done

python3 - "$tmp" <<'PY' || status=$?
from collections import Counter, defaultdict
from pathlib import Path
import re, sys

tmp = Path(sys.argv[1])
headers = {"jmotif.h", "jmotif_types.h"}
files = headers | {"canary.h"} | {p.name for p in Path("src").glob("*.cpp")}

def nodes(path):
    node = None
    with path.open(errors="replace") as dump:
        for line in dump:
            if line.startswith("@"):
                if node:
                    yield node
                fields = line.split(None, 2)
                node = fields if len(fields) == 3 else None
            elif node:
                node[2] += " " + line.strip()
    if node:
        yield node

def declarations(unit):
    names, scopes, decls, clones, templates = {}, set(), [], set(), set()
    for nid, kind, text in nodes(tmp / (unit + ".raw")):
        if kind == "identifier_node":
            name = re.search(r"strg: (\S+)", text)
            if name:
                names[nid] = name[1]
        elif kind in ("translation_unit_decl", "namespace_decl"):
            scopes.add(nid)
        elif kind in ("function_decl", "var_decl", "template_decl"):
            src = re.search(r"srcp: (.+?):(\d+)\b", text)
            name = re.search(r"name: (@\d+)", text)
            if not src or not name or Path(src[1]).name not in files:
                continue
            location = (Path(src[1]).name, int(src[2]), name[1])
            # Both the template and its instantiations refer to this location.
            if kind == "template_decl":
                templates.add(location)
                continue
            # A constructor or destructor may have a body only on a clone.
            orig = re.search(r"orig: (@\d+)", text)
            if orig and "body: @" in text:
                clones.add(orig[1])
            decls.append((nid, kind, text, location))
    for nid, kind, text, location in decls:
        if location in templates or "note: artificial" in text:
            continue
        file, line, name = location
        scpe = re.search(r"scpe: (@\d+)", text)
        yield (file, line, names.get(name, "?"), kind, text,
               nid in clones, bool(scpe and scpe[1] in scopes))

def external(text):
    return "link: extern" in text and "note: member" not in text

bad, canaries = set(), set()
declared = Counter()
inventory = 0
for file, line, name, kind, text, _, namespace_scope in declarations("headers"):
    if kind == "var_decl" and namespace_scope and "init: @" not in text:
        if file == "canary.h":
            canaries.add(name)
        elif file in headers:
            bad.add((file, line, name,
                     "variable declared in an internal header: not supported by this check"))
    elif kind == "function_decl" and file in headers:
        inventory += 1
        if external(text):
            declared[name] += 1
print(f"  {inventory} non-template function declarations in the headers-only dump "
      "(excluding artificial nodes)")

# GCC merges matching signatures, leaving one node per overload.
definitions = defaultdict(list)
for file, line, name, kind, text, has_clone, _ in declarations("all"):
    if kind != "function_decl":
        continue
    # GCC can give an inline definition both "body: undefined" and "body: @id".
    if "body: undefined" in text and "body: @" not in text and not has_clone:
        if file == "canary.h":
            canaries.add(name)
        else:
            bad.add((file, line, name, "undefined function"))
    elif external(text) and file != "RcppExports.cpp":
        definitions[name].append((file, line))

if not inventory or canaries != {"jmotif_variable_canary", "jmotif_check_canary"}:
    print("  canaries or headers missing: unexpected gcc dump format")
    sys.exit(2)
for file, line, name, issue in sorted(bad):
    print(f"  {file}:{line} {name}: {issue}")

# The counts cannot identify which overload lacks a declaration.
status = int(bool(bad))
for name, locations in sorted(definitions.items()):
    count, expected = len(locations), declared[name]
    if count > expected:
        where = ", ".join(f"{file}:{line}" for file, line in sorted(locations))
        print(f"  {name}: {count} external definition{'s' if count != 1 else ''} "
              f"({where}), {expected} header declaration{'s' if expected != 1 else ''}")
        status = 1
sys.exit(status)
PY
if [ "$status" -eq 0 ]; then
  echo "OK: src/jmotif.h, src/jmotif_types.h and src/ agree"
else
  echo "FAIL"
fi
exit "$status"
