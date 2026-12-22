# tools

Scripts for maintainers; `.Rbuildignore` keeps them out of the package. Run each from the
repository root. The header comment of each script says what it needs.

| script | what it does | CI workflow |
|---|---|---|
| `check_declarations.sh` | fails when `src/jmotif.h` or `src/jmotif_types.h` and the definitions in `src/` disagree (#78) | `declarations` |
| `fma_check.sh [LIBDIR]` | fails when the built package contains a fused multiply-add | `fp-contract` |
| `sanitizers.sh LIBDIR` | builds with ASan and UBSan and runs the tests | `sanitizers` |
| `correct_cuts.py` | regenerates the SAX breakpoints in `src/sax.cpp` | none |
| `span_budget.R` | regenerates the README table of RRA time by `span_cache_mb` | none |

`check_declarations.sh` needs gcc; it stops when `g++` is clang, as with Apple's command line
tools. Tested with gcc 13.3 (Linux) and Homebrew g++-16 (macOS arm64).
