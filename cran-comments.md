## jmotif 1.3.3 — CRAN submission

### Test environments
* local: Ubuntu 24.04, R 4.6.1, `R CMD check --as-cran` (TinyTeX, HTML Tidy)
* GitHub Actions: ubuntu / windows / macos, R release
* local: macOS 27.2 on Apple M5 Max (arm64), Homebrew R 4.6.2, Apple clang 21: tests pass

### R CMD check results
0 errors | 0 warnings | 1 note

* The note lists the non-portable flag `-mno-omit-leaf-frame-pointer`. It comes from the
  local Ubuntu R build configuration (`R CMD config CXXFLAGS`), not from the package, which
  sets no compiler flags.

### Downstream dependencies
None known.

### What changed since 1.3.2 (CRAN)

**Bug fix:** `find_discords_hotsax()` and `find_discords_brute_force()` now consider the
last window of the series; it was skipped as a candidate and as a nearest neighbour.

**Performance:** `find_discords_rra()` caches z-normalized grammar spans for the whole search
(1.5--3.4x faster, identical results). The new argument `span_cache_mb` (default 256) caps the
cache's memory; `0` disables it.

**Docs:** README examples refreshed to the current API.

### Previous release (1.3.1) note for CRAN

1.3.1 was a performance / memory release with identical numerical results on regression
tests; 1.3.0 introduced intentional behavioral alignment changes (documented in NEWS).
