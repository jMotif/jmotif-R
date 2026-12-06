## jmotif 1.4.0

### Test environments

* local: Ubuntu 24.04.5, R 4.6.2, g++ 13.3.0: `R CMD check --as-cran` (TinyTeX,
  HTML Tidy).
* GitHub Actions: R CMD check on Ubuntu (R release and R-devel), macOS and Windows
  (R release); the tests under ASan and UBSan on Ubuntu; a check for fused
  multiply-add instructions on Ubuntu arm64.

### R CMD check results

0 errors | 0 warnings | 1 note

* `Days since last update: 2`. 1.4.0 corrects results that 1.3.3 gets wrong (see
  below), so we submit it now rather than wait.

### Downstream dependencies

None: `tools::package_dependencies("jmotif", reverse = TRUE, which = "all")` on CRAN
returns none.

### Changes

Results change where 1.3.3 was wrong or disagreed with the Java (jmotif-sax 2.1.0)
and Python (saxpy 2.2.0) implementations: `NaN` imputation, z-normalization of flat
windows, the SAX breakpoints, RePair, and RRA's candidates and nearest neighbors.
Invalid arguments are now errors that name the argument. Rcpp moves from Depends to
Imports. NEWS.md lists each change.
