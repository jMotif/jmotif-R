## jmotif 1.5.0

1.5.0 follows 1.4.0 by a month; it completes the alignment with the Java and Python
implementations and fixes the R-devel NOTE. No further update is planned before
April.

### Test environments

* local: Ubuntu 24.04.5, R 4.6.2, g++ 13.3.0: `R CMD check --as-cran` (TinyTeX,
  HTML Tidy).
* GitHub Actions: R CMD check on Ubuntu (R release and R-devel), macOS and Windows
  (R release); the tests under ASan and UBSan on Ubuntu; a check for fused
  multiply-add instructions on Ubuntu arm64.

### R CMD check results

0 errors | 0 warnings | 1 note

* `Compilation used the following non-portable flag(s): '-mno-omit-leaf-frame-pointer'`
  on the local Ubuntu machine only. The flag comes from Ubuntu's build of R, not
  from the package.

CRAN's check page for 1.4.0 shows a NOTE on the two Fedora R-devel flavors under
"native routine registration": "Please ensure forceSymbols = TRUE in 'jmotif.so'."
1.5.0 calls `R_forceSymbols()`; under R-devel (2027-01-01 r91210, a local check
without the tests or the manual) that check now reports OK.

### Downstream dependencies

None: `tools::package_dependencies("jmotif", reverse = TRUE, which = "all")` on CRAN
returns none.

### Changes

New: Sequitur grammatical inference (`str_to_sequitur_grammar()`,
`find_discords_rra(grammar = "sequitur")`), `series_to_grammar()` for RePair and
Sequitur grammars, `classify_manyseries()` and `check_tfidf()`. `src/sequitur.cpp`
ports the Java Sequitur of jmotif-gi (GPL-2 or later); `DESCRIPTION` now names
Eibe Frank and Manfred Lerner, who wrote and adapted that code, as contributors
and copyright holders.

Results change. Under "exact" and "mindist" numerosity reduction an RRA rule
interval ends with the last window of its last word, as in jmotif-gi 2.2.0 (Java).
Under every strategy an uncovered run at either end of a series is an RRA candidate
only if it is at least `w_size` points long. `cosine_sim()` counts words outside the
model in the query's norm, as sax-vsm (Java) and saxpy (Python) do, and sums the
counts of a repeated word. `bags_to_tfidf()` and `cosine_sim()` keep class labels
such as "1", which came back as "X1".

Now errors: a factor, a matrix of other than one column or an array of three or more
dimensions as a series; invalid tokens, words or counts; non-ASCII class labels;
bags or models whose columns differ in length; a series longer than 2147483647
points. The brute-force and HOT-SAX searches count distance calls past 2^32, and
Ctrl-C stops a brute-force search. The C++ header `jmotif.h` is no longer installed;
no CRAN package links to jmotif. HOT-SAX, the brute-force discord search and the
SAX-VSM bag functions are faster. NEWS.md lists each change.
