# jmotif (development version)

## Results change

* Under "exact" and "mindist" numerosity reduction, an RRA rule interval ends with
  the last window its last word stands for, as in jmotif-gi 2.2.0; it used to end
  with that word's first window. An interval that ends with the series' last word
  reaches the end of the series. Under "none" a word stands for one window, and this
  rule changes nothing (#75).
* Under every strategy, "none" included, a run of points that no rule covers and
  that starts at the first point or reaches the last one is an RRA candidate only if
  it is at least `w_size` points long. Results change where such a run is at least
  `max(2, paa_size)` points long and shorter than `w_size`: the discord at that run
  disappears, or another candidate wins because its nearest neighbor was the run.
  On `ecg0606` with w 100, p 8, a 8 and "none", the top discord moves from the first
  31 points to points 379 to 479 (`start` 378, `end` 479) (#75).
* With either change, the `nn_distance` and `distance_calls` of the remaining
  discords can change, and RRA can return fewer discords or none. RRA reports a rule
  interval only if an interval of its length starts outside its exclusion zone; under
  "exact" and "mindist" the longer intervals vary more in length, so fewer qualify:
  `set.seed(136); x <- cumsum(rnorm(800))` with w 100, p 3, a 3 and "exact"
  gave the 5 discords asked for and now gives none (#75).
* `bags_to_tfidf()` and `cosine_sim()` keep class labels such as `"1"` and
  `"class-3"`. They came back as `"X1"` and `"class.3"`.
* `cosine_sim()` includes words outside the model in the query norm, as
  sax-vsm and saxpy do. For the bag with two a's and one b in #81, the first
  cosine changes from 1 to 0.894427190999916 (#81). A word in every class
  has zero weight and is outside the model. Over 4,200 classifications (the
  900 CBF and the 150 Gun_Point test series, under four parameter sets
  each), the cosines changed in 3,848 and no prediction changed. The sets
  are given as `w_size`, `paa_size`, `a_size` and `nr_strategy`, all with
  `n_threshold` 0.01. On CBF: 60, 6, 6, "exact"; 40, 5, 4, "mindist";
  30, 4, 3, "none"; 100, 8, 8, "exact". On Gun_Point: 33, 17, 15, "exact";
  40, 8, 5, "mindist"; 20, 4, 3, "none"; 60, 6, 4, "exact".
* Rounding can break an exact tie. For classes A `{a:1,z:1}`, B `{a:2,z:1}`
  and C `{z:1}` and query `{a:1,z:1}`, 1.4.0 gave 1, 1, 0 and chose A.
  The cosines are now 0.70710678118654746, 0.70710678118654757 and 0,
  choosing B as sax-vsm and saxpy do.
* `cosine_sim()` sums counts for duplicate words, as `bags_to_tfidf()`
  already did. It used to keep the last count (#83).
* `cosine_dist()` divides by each norm separately when the product of the
  squared norms overflows or underflows. Two identical rows `c(1e80, 0)`
  or `c(1e-90, 0)` gave distance 1 and now give 0. For a row norm above
  about 1.34e154 its square overflows: identical rows give `NaN`, and such
  a row paired with another gives distance 1 when their dot product stays
  finite. Entries below about 1.5e-154 have subnormal squares, and the
  distance loses accuracy (for example, rows `(x, 0)` and `(3x, 4x)`, whose
  distance is 0.4, give 0.3936 at `x = 1e-161` and 0.5528 at `x = 2e-162`).
  From about 1.57e-162 down an entry's square is zero, and identical rows
  of such entries give distance 1.

## Now an error

* `str_to_repair_grammar()` rejects tokens containing `R`, `$` or a backslash,
  and integers of 100000 or more, as jmotif-gi does. In 1.4.0, tokens with
  `$`, a backslash or such an integer gave valid grammars. Only a token that
  was itself a rule name, such as `R1`, could give wrong intervals or crash R
  (#80).
* `NA_character_` in `str_to_repair_grammar()`, which treated it as the
  token `"NA"` in 1.4.0. The new `str_to_sequitur_grammar()` also rejects
  `NA_character_` (#83).
* A leading, trailing or repeated space in `str_to_repair_grammar()` or the
  new `str_to_sequitur_grammar()`. The error gives the space's 0-based
  byte position. In 1.4.0 RePair counted empty tokens and gave three rules for
  `"a  b a  b"`. jmotif-gi 2.2.0 skips the extra spaces. The empty string
  still gives just R0 (#83).
* Unequal lengths of `words` and `counts` (#85) or a total above 2147483647
  for a word (#83) in `bags_to_tfidf()` or `cosine_sim()`. Unequal lengths
  could give a wrong result or crash R, and an overflowing total could
  give a NaN weight.
* A factor as the `counts` of a bag in `bags_to_tfidf()` or `cosine_sim()`.
  Its integer codes were used as counts: `factor(c("8", "1"))` counted as
  2 and 1.
* Missing, non-finite, negative or fractional counts in `cosine_sim()`.
  A missing count could give a cosine of -1 and 1.7 counted as 1 (#81, #83).
* A TF-IDF column of a different length from `words` in `cosine_sim()` (#85).
  In a plain list, 1.4.0 recycled a single weight across all words.
  With `list(words = c("a", "b", "c"), k = 1)` and bag `{a:2,b:1}`, the
  cosine was 0.7745966692414834.
* `bags_to_tfidf()` and `cosine_sim()` reject words in bags and in the
  TF-IDF model that are missing (`NA`), empty or non-ASCII. In 1.4.0,
  `cosine_sim()` read a missing model word as `"NA"`.
* `sax_via_window()`, `sax_by_chunking()`, `series_to_wordbag()`,
  `find_discords_brute_force()`, `find_discords_hotsax()` and
  `find_discords_rra()` reject a series longer than 2147483647 points.
  In 1.4.0 the length could wrap, so 4294967306 points passed the
  length check as 10 (#85).
* A non-ASCII class label in `bags_to_tfidf()`, `cosine_sim()` or the new
  `classify_manyseries()`. In 1.4.0, in a UTF-8 session, `cosine_sim()`
  returned a Latin-1 label as an invalid string and `bags_to_tfidf()` stopped
  with an `invalid multibyte string` error; under `LC_ALL=C` neither returned
  a label identical to the one given (#103).
* A factor, a matrix of other than one column, or an array of three or more
  dimensions, as a series (`ts` or `series`). In 1.4.0 a factor was read as its
  integer codes and the columns of a matrix were joined end to end (#104).

## New features

* `classify_manyseries()` classifies every row of a numeric matrix against a TF-IDF
  model from `bags_to_tfidf()`, checking the model once rather than once per row. For
  each row it returns the class with the largest cosine from `cosine_sim()` (breaking
  ties toward the first class in column order), or `NA_character_` when every class has
  the same cosine.
* `check_tfidf()` checks the words of a TF-IDF model that `bags_to_tfidf()` did not
  build. It stops on the words `cosine_sim()` rejects, on a word on two rows of
  the model, naming the word and both rows, and on an ASCII word marked as
  `"bytes"`, which a file in a save format from before R 1.4.0 can hold.
  `cosine_sim()` looks for neither of the last two: it uses a repeated word on
  both rows, and the result is then not a cosine.
* `str_to_sequitur_grammar()` infers a Sequitur grammar from a string of tokens and
  returns it in the form of `str_to_repair_grammar()`. For the same tokens it gives
  the grammar of jmotif-gi 2.2.0: the same rules, rule names and occurrences. As in
  jmotif-gi, a grammar can contain the same digram twice (see the README), and a
  token that contains `R`, `$` or a backslash, or is an integer of 100000 or more,
  is an error.
* `series_to_grammar()` builds a RePair or Sequitur grammar from a time series.
  Each rule gives both its SAX token intervals and the spans in series points
  that `find_discords_rra()` uses. R0 has no spans.
* `find_discords_rra()` has a new last argument `grammar`: `"repair"`, the default,
  or `"sequitur"`, which is what GrammarViz uses by default. With `"sequitur"` the
  discords are GrammarViz's for the same settings. With `"repair"` the results are
  those of a call without the argument.
* `DESCRIPTION` credits Eibe Frank and Manfred Lerner for the Java Sequitur of
  jmotif-gi, which `src/sequitur.cpp` ports.

## Interface changes

* The C++ header `jmotif.h` is no longer installed; it is internal, in `src/`. A
  package with `LinkingTo: jmotif` could use the constants and inline code of the
  header and can no longer; the functions it declared never linked from outside.
  The header now declares only what `src/` defines (#78).
* `.Call()` takes the package's native routines by symbol only
  (`R_forceSymbols()`), as the check of native routine registration in R-devel
  asks. A call by name from outside the package, such as
  `.Call("_jmotif_znorm", ts, 0.01, PACKAGE = "jmotif")`, is now an error (#102).

## Fixes

* `find_discords_brute_force()` and `find_discords_hotsax()` count distance
  calls past 2^32. In 1.4.0 the count wrapped: a brute-force search of 65,700
  points with a window of 4 made 4,315,635,942 calls and reported 20,668,646
  (#104).
* Ctrl-C stops `find_discords_brute_force()` before the next candidate. In 1.4.0
  the search ran to its end first (#104).

## Performance

These changes alter no result.

* `find_discords_hotsax()` and `find_discords_brute_force()` build one visit order
  per search; they built one for each candidate. On `ecg0606` (window 100, PAA
  size 3, alphabet size 3) HOT-SAX finds three discords in 16 ms, down from 56 ms.
  On a series of 50,000 points (PAA size 4, alphabet size 4) it finds one in
  0.11 s, down from 6.1 s. Brute force is about a fifth faster (#94).
* `series_to_wordbag()`, `manyseries_to_wordbag()` and `bags_to_tfidf()` build
  their data frames without R's `as.data.frame()`, and `bags_to_tfidf()` makes
  fewer copies of words and counts. The bags of the 900 CBF test series take
  29 ms, down from 130 ms (#94).
* `sax_via_window()`, the functions that call it, and `find_discords_hotsax()`
  build the SAX cuts once per series, not once per window; `min_dist()` converts
  each word once; `str_to_repair_grammar()` and `str_to_sequitur_grammar()` skip
  the per-token check on a string of lowercase words (#94).
* `cosine_sim()` keeps the bag in a hash table keyed by a word's bytes (#91).

## Documentation

* The help page of `find_discords_rra()` cites the RRA paper (Senin et al., EDBT
  2015); it cited the SAX-VSM paper (#82).
* The help page of `cosine_sim()` says cosine similarity where it said cosine
  distance (#82).
* The help page of `euclidean_dist()` no longer says "stops and the NAN is returned"
  under `seq2`; the text belongs to `early_abandoned_dist()` (#82).
* The README says which saxpy versions hold a rule's own name in `rule_string` (#82).
* The examples of `find_discords_hotsax()`, `find_discords_brute_force()` and
  `find_discords_rra()`, and the README's HOT-SAX plot, slice the series from
  `position + 1` (or `start + 1`); they began one point early.
* The help page of `sax_distance_matrix()` and the README say that the table
  holds squared distances; they said distances (#104).
* The help page of `find_discords_brute_force()` no longer says that a seed makes
  the distance-call count reproducible; the count does not depend on the seed
  (#104).
* Seven help pages give the authors of the motif paper in the paper's order
  (#104).
* The help page of `interpolate_nan()` lists `series_to_grammar()` and
  `classify_manyseries()` among the functions that impute (#104).
* The README's HOT-SAX figure shows the discord the text names,
  `ecg0606[431:530]`; it showed the window that starts 19 points earlier (#104).

# jmotif 1.4.0

In this section, jmotif-sax and saxpy mean jmotif-sax 2.1.0 and saxpy 2.2.0.

## Results change

* `NaN` and `NA` are interpolated, as in jmotif-sax and saxpy, in every SAX,
  word-bag and discord function but `znorm()` and `paa()`, and by the new
  `interpolate_nan()`. `NA` padding now adds words: bag each series without its
  padding and add the counts (#64, #65).
* A window whose standard deviation is below `n_threshold`, or `NaN`, becomes
  zeros, as in jmotif-sax: the middle letter of an odd alphabet, the one above
  the middle breakpoint of an even one. 1.3.3 left a flat window unchanged and
  gave `NaN` for a `NaN` deviation (#53).
* SAX breakpoints, also in `alphabet_to_cuts()`, are the correctly rounded
  normal quantiles: 4 of 12 million random-walk words change (#65, #67).
* The discord searches stop before a discord whose nearest-neighbor distance
  is below 1e-9, as in jmotif-sax and saxpy (#64).
* `str_to_repair_grammar()` replaces digrams left to right and breaks ties by
  the leftmost occurrence, as saxpy does; most grammars change, and RRA results
  with them (#54).
* RRA reports a rule interval only if an interval of its length starts outside
  its exclusion zone, as saxpy does and GrammarViz does not (#66).
* The discord searches' visit order no longer depends on the C++ library:
  seeded `distance_calls` agree on Linux and macOS, and HOT-SAX and RRA counts
  change. Discords and `nn_distance` do not, but exact RRA ties may swap (#68).

## Now an error

* In every function that fills `NaN`: a series with no valid value, an
  infinite value, or an interpolated value that overflows (#64, #65, #67).
* A z-normalization threshold that is not finite and > 0 (#57, #64).
* An `nr_strategy` other than `"none"`, `"exact"` or `"mindist"`; `"EXACT"`, for
  one, meant `"none"` (#66).
* `w_size`, `paa_size`, `a_size` or `discords_num` out of range or `NA`; the
  error names the argument. Non-integer values are still truncated (#52, #65,
  #66).
* Duplicate bag names or negative or non-whole counts in `bags_to_tfidf()`,
  and a negative, `NaN` or `NA` limit in `early_abandoned_dist()` (#66, #67).

## Interface changes

* Rcpp moves from Depends to Imports: scripts that call Rcpp after
  `library(jmotif)` need `library(Rcpp)` (#66).
* `str_to_repair_grammar()` returns the right-hand side as `rule_string`; it
  repeated the rule name (#66).
* The discord searches warn when they find no discord, and `subseries()` names
  a reversed or `NA` bound in its error (#52, #65, #66, #67).
* The C++ header `inst/include/jmotif.h` changed its RePair queue classes and
  declares new functions and `DISCORD_TOLERANCE` (#52 to #68).

## Fixes

* RRA compares a candidate with every interval outside its exclusion zone,
  places zero-coverage runs in series coordinates and keeps a run that reaches
  the end. It no longer fails with `vector::_M_range_check` or reports
  `nn_distance` 1.797693e+308; results change (#52, #65).
* `min_dist()` returns jmotif-sax's MINDIST; it squared the table twice and read
  only the first letter of a string (#52, #65).
* The C++ code no longer fuses multiply-adds: arm64 and x86-64 builds agree in
  every search tested, and near-tied discords can move on arm64 (#58, #59).

Audit evidence, with numbers and reproductions: <https://github.com/jMotif/jmotif-R/blob/master/notes/audit-2026-12.md>

# jmotif 1.3.3

* **Fixed:** `find_discords_hotsax()` and `find_discords_brute_force()` now consider
  the last window (start `n - w`), which was skipped both as a candidate and as a
  nearest neighbor. Results now match saxpy's exact brute force on 300 random-walk
  cases (was 13 mismatches for each).
* **Faster:** `find_discords_rra()` z-normalizes each grammar span once per
  compared length for the whole search, instead of on every distance call; spans
  of window length already used precomputed windows. The arithmetic is unchanged,
  so on x86-64 discords, NN distances and distance-call counts are bit-identical
  to 1.3.2; the search is 1.5--3.4× faster on the README test series (2.2× on
  dutch_power, 4.6 s → 2.0 s). On macOS arm64 an NN distance can differ from
  1.3.2 in the last bit (1 ULP on one of six values checked; positions and call
  counts unchanged): Apple clang fuses multiply-adds in 1.3.2's distance loop but
  not in the vectorized cached one, which rounds as x86-64 does.
* **New argument:** `find_discords_rra(..., span_cache_mb = 256)` caps that cache's
  memory. The cache grows only to what the search needs (about 64 MiB on
  dutch_power, n = 35,040); when the cap is reached, new spans are computed on every
  call. `0` disables the cache and `Inf` removes the cap. Every setting gives the
  same results, because `0` runs the cache's code and stores nothing. Search time
  on dutch_power: 4.6 s off, 4.5 s at 16 MiB, 3.8 s at 32 MiB, 2.1 s at 64 MiB,
  2.0 s at 256 MiB. On a 537k-point ECG the uncapped cache
  raised peak memory from 588 MiB to 1.9 GiB for a 3.5% speedup.
* **Docs:** README consistency pass (current API in every example, real outputs,
  RePair spelling, links); `R/RcppExports.R` regenerated, so its roxygen blocks
  carry the `@examples` the `.Rd` files already had. The `seed` documentation of
  `find_discords_hotsax()`, `find_discords_brute_force()` and `find_discords_rra()`
  now says the trajectory and distance-call count are reproducible on one
  platform only: the visit order comes from `std::shuffle`, whose algorithm
  differs between libstdc++ (Linux) and libc++ (macOS). Discords and NN distances
  do not depend on the order.

# jmotif 1.3.2

* **Fixed:** RRA phase-2 `visit_array` buffer sized to grammar interval count (was
  series length); could overflow and **segfault** when `seed >= 0` enabled the
  seeded random-search path. Tier-B tests now exercise `seed = 0` on ecg0606.
* **Tests:** tier-B RRA conformance pins on ecg0606 — exact span and NN distance at
  w100 and w120 (`seed = 0`); w150/p7/a4 asserts the top discord is not a
  zero-distance boundary gap.
* **Docs:** README lists CRAN install first; fix header anchors for SAX-VSM and
  RePair; rename RePair walkthrough to §7.1; link saxpy **2.0.1** on PyPI;
  roxygen `\examples{}` on `sax_via_window`, SAX-VSM bag/TF·IDF helpers, and
  `cosine_sim`; clarify `cosine_dist()` title and `find_discords_rra()` defaults
  in `.Rd` files; Codecov badge URL → `app.codecov.io` (CRAN incoming check).
* **Packaging:** ship `NEWS.md` in the tarball; exclude agent audit HTML from
  builds; refresh `DESCRIPTION` summary; roxygen2 8.0.0 metadata.

# jmotif 1.3.1

* Memory and performance (Phases 1–4):
  - Fix memory leaks in RePair grammar (`rule_record` by-value), RRA, and
    `cosine_sim` (Valgrind-clean on long runs).
  - HOT-SAX: precompute z-normed sliding windows (~1.4× on ecg0606, ~17× on
    longer series); identical discord positions and distances.
  - SAX sliding window: `_paa2` in-place fractional PAA, `_znorm_slice`,
    unified `_sax_via_window` path (~2.3× on bag construction).
  - RRA: fused normalized distance, precomputed `w_size` z-norm windows
    (~1.3× on ecg0606); identical results and distance-call counts.
* Safety: `idx_to_letter()` validates index range [1, 26].
* Internal: use `_is_equal_mindist(std::string)` in SAX numerosity reduction;
  remove unused HOT-SAX state; clarify `cosine_dist()` roxygen.

# Version 1.3.0
  Matrix Profile / MASS convention:
  - znorm now uses POPULATION standard deviation (divide by n) instead of
    sample std (n-1). Each normalized window then has empirical variance
    exactly 1, the assumption behind SAX's equiprobable Gaussian breakpoints.
  - SAX symbol assignment maps a value exactly on a breakpoint to the symbol
    ABOVE the cut (cuts[j] <= ts[i]), matching the jmotif Java original and
    saxpy. Previously a strict `<` mapped on-cut values to the symbol below.
  - PAA: fixed a floating-point boundary bug in the fractional PAA (_paa2,
    the public paa() / sax_by_chunking path). The final segment break
    paa_num * (len/paa_num) can round above len in IEEE-754 (e.g. 7*(29/7) =
    29.000000000000004), which dropped the last sample from the final segment
    and corrupted its mean on ~5-6% of non-divisible (n, paa_num) shapes. The
    final break is now snapped to len, matching the saxpy / Java fractional PAA.
  NOTE: all three are behavioral changes -- SAX words for windows whose
  normalized PAA values fall near a breakpoint may differ from 1.2.x output.
* HOT-SAX and brute-force discord discovery now measure the nearest-neighbor
  distance on Z-NORMED windows (the SAX premise of shape similarity):
  - find_discords_hotsax: the three internal _znorm() calls had been left
    commented out, so distances were computed on RAW subsequences -- it reported
    raw-amplitude outliers (e.g. ecg0606 pos 411 / 1.50) instead of true
    z-normed shape discords (pos 430 / 5.28). The windows are now z-normed and
    compared with an early-abandoning Euclidean distance.
  - find_discords_brute_force now z-normalizes too and gained an `n_threshold`
    parameter (default 0.01); previously it had no threshold and ran on raw
    subsequences. It is again a valid z-normed reference for HOT-SAX.
  - Both now use a deterministic lowest-index tie-break and a +/-(w-1) exclusion
    zone, so results are reproducible and match saxpy / Java exactly
    (ecg0606 top discords: 430/5.279, 318/4.176, 2080/2.393).
  NOTE: behavioral change -- discord positions/distances differ from 1.2.x,
  which reported raw-distance discords.

# Version 1.2.1
* Fixed CRAN WARN issue by removing C++ requirement from description

# Version 1.2.0
* Fixed blocking C++ issues with RcppArmadillo 
* Removed hard requirement for C++ 11
* Fixed R exports into the namespace
* Fixed occasional RRA discord exception when hitting outside of interval
* Fixed broken tests
* Improved some code for efficiency

# Version 1.1.1
* Fixed std::bind2nd deprecation warning.

# Version 1.1.0
* Fixed deprecation and comparison warnings, C++ 11 compatibility.

# Version 1.0.3
* Fixed vector overruns in RRA.

# Version 1.0.2.900

* Pre-release development version.

* (Correction, 2026-12-03: this heading read 1.0.2.9000. CRAN published this
  release as 1.0.2.900 on 2016-06-09.)

* Added the Re-Pair grammatical inference algorithm implementation.

* Added grammatical "rule coverage" curve implementation facilitating 
  a time series anomaly discovery.

* Added RRA (Rare Rule Anomaly) algorithm implementation for grammar-based variable 
  length time series anomaly discovery.

# Version 1.0.2

* Added the HOT-SAX time series discord finding algorithm implementation.

* Added the brute-force time series discord finding algorithm implementation 
  based on the early-abandoning Euclidean distance.

# Version 1.0.1

* CRAN submission bug fixes.

# Version 1.0.0

* Initial submission.
