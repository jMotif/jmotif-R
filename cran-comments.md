## jmotif 1.4.0

### Test environments

* local: Ubuntu 24.04.5, R 4.6.2, g++ 13.3.0: `R CMD check --as-cran` (TinyTeX,
  HTML Tidy).
* GitHub Actions: R CMD check on Ubuntu (R release and R-devel), macOS and Windows
  (R release); the tests under ASan and UBSan on Ubuntu; a check for fused
  multiply-add instructions on Ubuntu arm64.

### R CMD check results

0 errors | 0 warnings | 2 notes

* `Days since last update: 2`. 1.4.0 corrects results that 1.3.3 gets wrong (see
  below), so we submit it now rather than wait.
* `-mno-omit-leaf-frame-pointer` comes from the local R configuration
  (`R CMD config CXXFLAGS`). The package's `Makevars` sets only an include path and a
  define.

### Downstream dependencies

None: `tools::package_dependencies("jmotif", reverse = TRUE, which = "all")` on CRAN
returns none.

### Changes

Results change where 1.3.3 was wrong or disagreed with the Java (jmotif-sax) and
Python (saxpy) implementations: `NaN` imputation, z-normalization of flat windows,
the SAX breakpoints, RePair, and RRA's candidates and nearest neighbours. Invalid
arguments are now errors that name the argument. Rcpp moves from Depends to Imports.
NEWS.md lists each change.
