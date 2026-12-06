# jmotif (development version)

* **Changed, distance calls change:** `find_discords_hotsax()`,
  `find_discords_brute_force()` and `find_discords_rra()` visit candidates in
  the order of a Fisher-Yates shuffle over the raw output of `std::mt19937`,
  whose values the C++ standard fixes. HOT-SAX visits equally frequent words in
  the order of their first occurrence, and RRA visits equally frequent rules in
  ascending rule id, as GrammarViz does. Up to 1.3.3 the order came from
  `std::shuffle` (in RRA with `std::default_random_engine`) and, for ties, from
  `std::unordered_map` iteration; libstdc++ (Linux) and libc++ (macOS)
  implement both differently, so the seeded `distance_calls` counts differed
  between the two. Which of two exactly tied RRA discords is reported first
  no longer depends on hash-table iteration either. Discords and `nn_distance` do not change: on
  120 seeded random walks the three searches report the same discords as
  before. `distance_calls` change once, with this release:
  `find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5, seed = 42)` gave 22603,
  35318, 43282, 37534 and 48876 calls on Linux and gives 22412, 28527, 34290,
  28379 and 44096; RRA's counts change with and without a seed. Brute force's
  counts do not change. Without a seed, HOT-SAX and brute force still draw a
  new order on each run.
* **Changed, results change:** `find_discords_rra()` reports a grammar-rule
  interval only if an interval of the same length starts outside its
  exclusion zone. Without one, its nearest neighbour was a shorter or longer
  interval resampled to its length, at a distance the resampling made up.
  Zero-coverage runs (`rule_id` -1) stay candidates. saxpy's pull request #42
  makes the same change; GrammarViz has not made it (corrected, 2026-12-06:
  this entry said both make it). The man page of `find_discords_rra()` now
  describes the rule. On `sin(2 * pi * (0:599) / 50)` (w 50, PAA 4, alphabet 4,
  `"none"`) 1.3.3 reported 251-500, an interval of the longest rule, at
  0.1417218; RRA now reports 0-51 at 0.0179222, whose closest interval of
  length 51 outside its zone, 301-352, is one sample out of phase (corrected,
  2026-12-06: this entry gave 203-452 at 0.1417725, the development version's
  result before the rule). On 60 random walks (n 300,
  w 30, PAA 4, alphabet 4) the top discord is unchanged with `"none"` and
  `"exact"` and changes in 5 with `"mindist"` (one of them now has no
  discord), where the occurrences of one rule differ in length. When no
  candidate is eligible, RRA returns no discord and warns `find_discords_rra()
  found no discord: no candidate is eligible, or none has a distance of at
  least 1e-9 to a neighbour outside its exclusion band`. On `set.seed(51);
  cumsum(rnorm(300))` (w 30, PAA 4, alphabet 4, `"mindist"`), where no
  candidate is eligible, 1.3.3 reported 33-71 with `nn_distance`
  1.797693e+308 (the largest double) after 0 distance calls; RRA now returns
  no discord, with that warning (corrected, 2026-12-06: this entry said the
  warning used to name only the distance, which no release did).
* **Changed:** an unknown `nr_strategy` is an error:
  `'nr_strategy' must be one of "none", "exact" or "mindist", got "EXACT"`,
  in `sax_via_window()`, `series_to_wordbag()`, `manyseries_to_wordbag()` and
  `find_discords_rra()`. Since at least 1.0.3 any other value, upper case
  included, meant `"none"`: on `set.seed(42); cumsum(rnorm(300))` at w 30,
  PAA 4 and alphabet 4, `"EXACT"` gave 271 words, one per window as with
  `"none"`, where `"exact"` gives 144 (corrected, 2026-12-06: this entry did
  not name the walk).
* **Changed:** `str_to_repair_grammar()` returns each rule's right-hand side
  as `rule_string`, as the README table shows: `"abc abc"` for R1 and
  `"R1 cba"` for R2. Since at least 1.0.3 it repeated the rule name (`"R1"`).
  The man page now describes the returned list.
* **Changed:** `sax_by_chunking()` names the argument and the value in its
  errors, as the sliding-window functions do: `'paa_size' must be between 1
  and the series length (300), got 0` (1.3.3: `'paa_num' must be at least 1`;
  1.0.3 returned an empty result) and `'a_size' must be between 2 and 20, got
  21` (was `'a_size' is invalid`, also in `alphabet_to_cuts()`,
  `series_to_string()` and `series_to_chars()`).
* **Changed:** `bags_to_tfidf()` stops when two bags have the same name (the
  second was read as the first, and the table came back empty) and when a
  count is not a whole number (1.9 counted as 1). `early_abandoned_dist()`
  stops on a negative, `NaN` or `NA` limit (a limit of -2 was squared and
  worked as 2). `subseries()` with `start` after `end` says so instead of
  failing with `negative length vectors are not allowed`. All four behaved so
  since at least 1.0.3.
* **Changed:** `bags_to_tfidf()` also stops on a negative count, with
  `the counts in bag "b" must be whole numbers >= 0, got -1`; since at least
  1.0.1 a count of -1 gave the word a weight of `-Inf`. `subseries()` with an
  `NA` bound stops with `'start' must not be NA` (`'end'` for the other bound);
  1.3.3 said `provided start and stop indexes are invalid.` for an `NA` start
  and `negative length vectors are not allowed` for an `NA` end. The messages of
  `bags_to_tfidf()` and `early_abandoned_dist()` spell infinities as R does,
  `Inf` and `-Inf`; on the development version they read `inf` and `-inf`.
* **Changed:** Rcpp moves from Depends to Imports, so `library(jmotif)` no
  longer attaches Rcpp. A script that calls Rcpp functions after
  `library(jmotif)` needs `library(Rcpp)`.
* **Checks:** gcc 13 with `-Wall -Wextra -pedantic` reports no warning in the
  package's own code (it reported an unused parameter and four signed and
  unsigned comparisons).
* **Changed:** an infinite value in a series is an error. Every function that
  imputes `NaN` and `NA` (`sax_via_window()`, `sax_by_chunking()`,
  `series_to_wordbag()`, `manyseries_to_wordbag()`,
  `find_discords_brute_force()`, `find_discords_hotsax()`,
  `find_discords_rra()` and `interpolate_nan()` itself) checks the series
  first and stops at the first `Inf` or `-Inf` with
  `series must be finite, got Inf at index 51` (counted from 1;
  `manyseries_to_wordbag()` adds `in row 2 of 'data'`). jmotif-sax and saxpy
  give the same message, with the index counted from 0 (saxpy since its pull
  request #41). On the development
  version the windows holding `Inf` z-normalized to zeros:
  `sax_via_window(c(sin(1:50), Inf, sin(1:50)), 10, 4, 4, "none", 0.01)`
  returned 92 words; 1.3.3 stopped with `'idx' is out of range [1, 26]`.
  `interpolate_nan(c(Inf, NA, 1))` returned `c(Inf, NaN, 1)` and is now an
  error. A gap whose interpolation overflows is an error too, at the first
  filled position: `interpolate_nan(c(1.7e308, NA, -1.7e308))` stops with
  `series must be finite, got -Inf at index 2`, because the difference of the
  two values exceeds the largest double. The product with `k - i0` can
  overflow before the division: `interpolate_nan(c(0, NA, NA, NA, 1.5e308))`
  stops with `got Inf at index 3`, though the exact value there is 7.5e307
  (corrected, 2026-12-06: this entry said such a gap is filled with `Inf` or
  `-Inf`, as the development version did). Other inputs give the same values
  as before.
* **Changed:** `series_to_string()` and `series_to_chars()` also reject
  infinite values with the message above, and impute `NaN` and `NA` as the
  other functions do. In 1.3.3 both mapped `Inf` to the top letter and stopped
  on `-Inf`, `NaN` and `NA` with `'idx' is out of range [1, 26]`;
  `series_to_string(c(-1, NaN, 1), 3)` now gives `"abc"`. A series of `NaN`
  and `NA` only is an error, as elsewhere.
* **Changed, results change in rare windows:** the SAX breakpoints are the
  normal quantiles of `k / a`, correctly rounded: `tools/correct_cuts.py`
  computes them with mpmath at 60 digits and writes the nearest doubles as
  17-digit literals. (Corrected, 2026-12-06: this entry first took the doubles
  `scipy.stats.norm.ppf(k / a)` gives, from `tools/normal_cuts.py`; 116 of the
  190 cuts move from those by 1 to 7 ulp, and the cuts are now symmetric about
  0. Between the two, no word changes on the package datasets listed below,
  nor do the discords and classifications, nor any of the 84 million words of
  12 walks of a million points (w 32, PAA 8, alphabets 3, 4, 5, 6, 7, 10 and
  20).) Since 1.0.2.900 the cuts for alphabets 3 and 4 had 7 digits (`-0.4307273`,
  `-0.6744898`) and the others 15; 1.0.1 and 1.0.2 had two (`0.43`, `0.67`). A
  value that falls between an old and a new cut changes its letter. With
  `set.seed(1); x <- cumsum(rnorm(1e6))`, `sax_via_window(x, 32, 8, 4, "none",
  0.01)` gave `"aabccddb"` at window 76296 in 1.3.3 and gives `"aabcdddb"`:
  the fifth PAA value, 0.67448976, lies between the old cut 0.6744898 and the
  new 0.67448975019608171. In 12 such walks 4 of 12 million words changed. On
  `ecg0606`, `CBF` and `Gun_Point` (2.9 million windows: every training and
  test series at w 30 and 60, PAA 4 and 6, alphabets 3, 4, 5, 6, 8, 10 and 20;
  `ecg0606` also at w 100 and 150, PAA 3, 4 and 8, alphabets 3, 4, 6 and 10) no word changed;
  the new cuts alone leave the HOT-SAX, brute-force and RRA discords on
  `ecg0606` and the 900 of 900 `CBF` classifications unchanged.
  `alphabet_to_cuts()`, `sax_distance_matrix()` and `min_dist()` return the
  new values: `min_dist("a", "d", 4)` gives 1.3489795003921634, the distance
  between the cuts -0.67448975019608171 and 0.67448975019608171 (1.3.3
  returned 1, through the `min_dist()` faults fixed below). R's `qnorm()` differs from the correctly rounded
  quantiles in the last bits in 123 of the 190 cuts, so the package does not
  compute them with it.
* **Fixed, results change:** `find_discords_rra()` compares a candidate with
  every interval that starts outside its exclusion zone. It skipped every
  interval that shared a start with an occurrence of the candidate's own rule,
  intervals of other rules and lengths included, so it could miss the nearest
  neighbour, overstate `nn_distance` and report another discord. With
  `set.seed(3); x <- cumsum(rnorm(200))`,
  `find_discords_rra(x, 20, 3, 3, "none", 0.01, 1)` gave 164-185 in 1.0.2.900
  (the first release with RRA) and in 1.3.3 (nn 0.2041668), and gives 116-137
  (nn 0.200157), the top discord of an exhaustive search over the same
  candidates. On 100 random walks (n 200, w 20, PAA 3, alphabet 3, `"none"`)
  1.3.3's top discord differed in position from an exhaustive search over
  1.3.3's own candidates (its grammar intervals and the zero-coverage runs
  that a covered point closes; 1.3.3 had no run that reaches the end) in 3 of
  the 99 walks without a tie, and in `nn_distance` alone in 1 more; its first
  three discords differed in position in 18 of 98. Now none differs, in 100
  and 98 walks without a tie (corrected, 2026-12-06: this entry gave 4, 5 and
  21, from a reference that added the run reaching the end). On `ecg0606` (PAA 4, alphabet 4, `"none"`, four
  discords, seed 0) 1.3.3 gave 430-531, 316-417, 2077-2180 and 14-117 at
  window 100, and the development version gives 431-532, 318-419, 18-119 and
  1197-1298; at windows 120 and 150 the discords differ too. This fix and the
  RePair change below both contribute.
* **Changed:** `find_discords_brute_force()` and `find_discords_hotsax()` warn
  when they find no discord, as `find_discords_rra()` does:
  `find_discords_hotsax() found no discord: no candidate has a distance of at
  least 1e-9 to a neighbour outside its exclusion band`. They returned the
  empty data frame silently.
* **Fixed:** `min_dist()` read only the first letter of each element, so on
  two single strings it compared their first letters: `min_dist("abc", "cba",
  3)` returned 0.8614546 on the development version and 0 in 1.3.3 (and in
  1.0.1). It now splits strings into letters, so `"abc"` and
  `c("a", "b", "c")` give the same result, 1.2182808.
* **Changed:** `sax_via_window()` with a window longer than the series stops
  with `'w_size' must be between 1 and the series length (10), got 11`, the
  message the other sliding-window functions give. Since 1.0.3 it said
  `sliding window is longer than timeseries`.
* **Checks and docs:** tests pin the exclusion zones of brute force, HOT-SAX
  and RRA, the non-overlap bound `|i - j| >= w_size` and the 1e-9 tolerance
  against exhaustive searches. The `sax_via_window()` example no longer calls `data(ecg0606)`, which warned (the data file is
  `ECG0606.rda`; lazy loading provides `ecg0606`). The README describes RRA's
  candidate order and where its results differ from GrammarViz's.
* **Changed, results change:** `NaN` and `NA` in the input series are imputed
  by linear interpolation before any other work, by the rule jmotif-sax (Java)
  and saxpy apply, with the same values bit for bit. A run of them between
  valid values at positions `i0` and `i1` gets
  `x[i0] + (x[i1] - x[i0]) * (k - i0) / (i1 - i0)`; leading ones take the
  first valid value and trailing ones the last. `Inf` is a valid value and is
  kept (superseded, 2026-12-06, by the first entry above: an infinite value is
  now an error). This applies to `sax_via_window()`, `sax_by_chunking()`,
  `series_to_wordbag()`, `manyseries_to_wordbag()` (each row),
  `find_discords_brute_force()`, `find_discords_hotsax()` and
  `find_discords_rra()`; `znorm()` and `paa()` do not impute. The new function
  `interpolate_nan()` applies the rule on its own. A series of `NaN` and `NA`
  only is an error, such as `'ts' holds only NaN or NA, so there is no value to
  impute from`. In 1.3.3 an `NA` stopped the sliding window with a warning:
  `sax_via_window()` on `sin(1:100)` with an `NA` at point 60 (window 10) gave
  50 words and the warning `encountered an Na and stopped processing at 59`,
  and now gives 91 words and no warning. An `NA` in the first window stopped
  `find_discords_rra()` in 1.3.3 with an error: `'idx' is out of range [1,
  26]` for an `NA` at point 1, 25 or 49 of `sin((1:300) / 5)` (window 50),
  and the warning above followed by `std::bad_alloc` for one at point 50, the
  window's last point (on the development version it returned no discord). A
  `NaN` stopped
  `sax_via_window()` in 1.3.3 with `'idx' is out of range [1, 26]` (on the
  development version its windows mapped to zeros). The README's advice to pad
  series of uneven length with `NA` no longer holds: the padding is imputed
  with the last value of the series and adds words. With two of the ten
  class-1 rows of `CBF`'s training set cut to 100 and 80 points and padded with
  `NA`, `manyseries_to_wordbag(..., 60, 6, 6, "exact", 0.01)` gave 395 words
  (249 distinct) in 1.3.3 and gives 443 (271 distinct); calling
  `series_to_wordbag()` on each row without its padding and adding the counts,
  as the README now shows, gives the 1.3.3 bag exactly.
* **Changed, results change:** a discord whose nearest-neighbour distance is
  below 1e-9 is not reported: a distance that small is round-off between two
  copies of one pattern. `find_discords_brute_force()`,
  `find_discords_hotsax()` and `find_discords_rra()` stop at the first such
  discord and return the ones found before it, with no message (corrected,
  2026-12-06: brute force and HOT-SAX now warn when they return no discord,
  as RRA does; see above).
  jmotif-sax and saxpy use the same tolerance. In 1.3.3 brute force and
  HOT-SAX stopped only at a distance of exactly 0 and RRA never stopped on
  distance (the development version stopped RRA at 0). On a repeated sine,
  `sin(2 * pi * (0:599) / 50)` with window 50, brute force and HOT-SAX gave
  three discords at about 3e-14 and now give none; RRA (PAA 4, alphabet 4)
  gave 251-500 at 0.14 and two discords below 1e-15, and now gives one, 0-51
  at 0.018, under the same-length rule of the first entry (corrected,
  2026-12-06: this entry gave 1.3.3's discord as 203-452, a development-version
  result). With a
  bump of 1.5 added at points 301 to 310 (the entry did not give the size;
  with 1 the distances are 2.46 and 2.13), brute force and HOT-SAX keep their two
  discords (3.33 and 2.89) and drop the third (3.2e-14). RRA's warning when it
  finds no discord now reads `no candidate has a distance of at least 1e-9 to a
  neighbour outside its exclusion band` (corrected, 2026-12-06: it now begins
  `no candidate is eligible, or none has`; see the first entry). Searches
  whose discords all lie at 1e-9 or more give the same results as before.
* **Changed:** the z-normalization threshold must also be finite. `Inf` is now
  an error, as 0 is, in every function that takes a threshold:
  `'n_threshold' must be finite and > 0, got Inf` (`'threshold'` in
  `znorm()`). Every rejected threshold now gets the message with
  "finite and > 0"; the entry below quotes the earlier wording. 1.3.3 accepted
  `Inf` and left every window unchanged (`znorm(c(1, 2, 3, 5), Inf)` returned
  `c(1, 2, 3, 5)`); the development version mapped every window to zeros.
  jmotif-sax and saxpy make the same change.
* **Checks and docs:** the R CMD check workflow also runs on R-devel (ubuntu),
  which CRAN checks too; R release still runs on ubuntu, macOS and Windows.
  The README drops its Codecov badge: only the Travis CI configuration, removed
  as dead in #42, ever uploaded coverage, so the badge showed a figure from the
  last upload, in February 2020.

* **Changed:** the z-normalization threshold must be a number > 0. `znorm()`,
  `sax_via_window()`, `sax_by_chunking()`, `series_to_wordbag()`,
  `manyseries_to_wordbag()`, `find_discords_brute_force()`,
  `find_discords_hotsax()` and `find_discords_rra()` now stop with an error
  such as `'n_threshold' must be > 0, got 0` when the threshold is 0, negative,
  `NaN` or `NA`. Every release up to 1.3.3 accepted any value without a
  warning: at 0, below 0, `NaN` or `NA`, a flat window (SD 0) passed the SD
  test and was divided by zero, so `znorm()` returned `NaN` and the SAX-based
  functions stopped with the unrelated error `'idx' is out of range [1, 26]`.
  On the development version, after the change below, a `NaN` or `NA`
  threshold mapped every window to zeros, and 0 still gave the `'idx'` error.
  These values now raise the error above. `Inf` is
  still accepted and maps every window to zeros. jmotif-sax and saxpy make the
  same change. (Superseded, 2026-12-05, by the entry above: `Inf` is now an
  error too, and the message reads `must be finite and > 0`.)
* **Changed, results change:** z-normalization returns zeros when the standard
  deviation of a window is below `n_threshold` or is NaN, as jmotif-sax (Java)
  does. Since the first release jmotif-R returned the window unchanged. This
  applies to `znorm()` and to every function that normalizes windows:
  `sax_via_window()`, `sax_by_chunking()`, `find_discords_hotsax()`,
  `find_discords_brute_force()`, `find_discords_rra()`, `series_to_wordbag()`
  and `manyseries_to_wordbag()`. A flat window now maps to the middle letter
  (`"bbb"` at alphabet 3, `"ccc"` at alphabet 4) instead of a letter set by its
  level (a window of 5.0 gave `"ccc"` and `"ddd"`). A window holding `NaN` or
  an infinite value gave `NaN` and now gives zeros; so does `znorm()` on a
  vector with an `NA`. A window of one point is always flat, so
  `sax_via_window()` with `w_size` 1 now returns the middle letter everywhere,
  as jmotif-sax does (`c(5, 5, -2, 0.3, 0, 7.7)` at alphabet 4 gave
  `d d a c c d` and gives `c c c c c c`); saxpy now does the same
  (seninp/saxpy#29) except in its `"repeat"` mode, which still skips
  z-normalization at window 1. On 307 cases with flat and near-flat windows (random
  walks and hand-made series), `sax_via_window()` words now equal jmotif-sax's
  in every window; before, 5,937 of 56,741 windows differed. Discord searches
  now see two flat windows as identical, and every other window is at the same
  distance from a flat one (`sqrt(w_size)` in brute force and HOT-SAX), so on
  series with flat stretches many candidates tie at that distance. On 50 random
  walks with flat stretches (n = 600, w = 40) the top discord moved in 48 for
  brute force and HOT-SAX, in 49 for RRA with `"none"` and in 19 with
  `"exact"`. Results on `ecg0606`, `CBF` and the
  jmotif-conformance cases other than `sax_via_window_flat` are unchanged.
* **Changed:** the standard deviation in z-normalization now uses jmotif-sax's
  corrected two-pass formula, var = (sum(d^2) - sum(d)^2 / n) / n with
  d = x - mean, clamped at 0. jmotif-R already took two passes (mean first,
  then squared deviations) but lacked the sum(d)^2 / n term, which removes the
  rounding error of the mean. The term matters only for large values with a
  small spread: 100 copies of 1e13 + 0.1 had an SD of 0.0176, above the 0.01
  threshold, and normalized to all -1 (`"aaaa"`); the SD is now 0. On
  `ecg0606` all 220,000 values of the window-100 z-normalizations are
  bit-identical to 1.3.3 on x86-64. (Correction, 2026-12-05: this sentence did
  not name the platform. 1.3.3 fuses the standard deviation where the compiler
  emits FMA, as on arm64 (see the entry on fused multiply-adds below); built on
  x86-64 with gcc made to fuse as on arm64 (`-mfma
  --param=avoid-fma-max-bits=0`), 1.3.3 differs from this version in 32,980 of
  the 220,000 values. So on arm64 the values can differ from 1.3.3.)
* **Changed, results change:** `str_to_repair_grammar()` replaces the
  occurrences of a digram left to right, as Java GI's RePair does; since at
  least 1.0.3 it went right to left. In a run the first pair now becomes the
  rule: `"a a a"` gives R0 `"R1 a"` with R1 at 0 (was `"a R1"` with R1 at 1),
  and `rule_interval_starts` now ascend. Among equally frequent digrams it
  takes the one whose leftmost occurrence in the current string comes first.
  The choice used to follow `std::unordered_map` iteration, which differs
  between C++ standard libraries. On 600 inputs without ties the grammar now
  equals Java GI's (R0, every rule, occurrences in order) in all 600; before,
  in none. saxpy made the same change, and the two now build identical
  grammars on 1,407 test strings, 703 of them with ties (before: 779
  identical). Grammars change on most SAX strings, and RRA results with them.
  `ecg0606` (paa 4, alphabet 4, `"none"`, seed 0): the top discord at w = 100
  moves from 430-531 (nn 0.05423568) to 431-532 (nn 0.05273715), GrammarViz's
  span; at w = 120 it stays 430-551, nn 0.04856149 to 0.04701224; at w = 150
  it moves from 1283-1458 to 2042-2199. On 60 random walks (n = 300, w = 30)
  the top discord moved in 39 with `"none"`, 20 with `"exact"` and 2 with
  `"mindist"`, and it still equals an exhaustive search over the grammar's
  candidates in every case without a tie.
* **Fixed, values change:** `min_dist()` squared the lookup table a second time
  (the table already holds squared distances), so it returned
  `sqrt(sum(d^4))` instead of `sqrt(sum(d^2))`. For one-letter strings it went
  through `diag()` of a scalar, which builds an identity matrix, and returned
  0 for "a" vs "c" at alphabet 3. Both bugs date from at least 1.1.0. It now
  returns 0.8614546 for "a" vs "c" and 1.2182808 for "abc" vs "cba" at
  alphabet 3, as Java's `saxMinDist` does (corrected, 2026-12-06: for "abc"
  vs "cba" given as letter vectors; given as two strings it returned
  0.8614546 until the `min_dist()` fix above); the tests that pinned the old values
  are corrected. Nothing else in the package calls `min_dist()`.
* **Fixed, results change:** `find_discords_rra()` read the series positions of
  zero-coverage runs (spans no grammar rule covers, reported as `rule_id` -1)
  as SAX-token indexes when it compared one run with the others. With
  `"exact"` or `"mindist"` numerosity reduction this stopped with
  `vector::_M_range_check` (17 and 35 of 60 random walks, n = 300, w = 30) or
  gave a wrong nearest neighbour; with `"none"` it skipped some true
  comparisons. Each run is now compared with the other candidate intervals in
  series coordinates, as in GrammarViz. Present since at least 1.1.0.
* **Fixed, results change:** `find_discords_rra()` dropped a zero-coverage run
  that reaches the end of the series; it is now a candidate, as in GrammarViz.
* **Fixed, results change:** `find_discords_rra()` could report a discord with
  `nn_distance` 1.797693e+308 (the largest double) when a candidate had no
  neighbour outside its exclusion band. Such a candidate is now skipped, and the
  search stops when the best remaining candidate has a zero distance, as in
  GrammarViz. On 60 random walks (n = 300, w = 30, paa 4, alphabet 4) the top
  discord now matches an exhaustive search over the same candidates in every
  case without a tie; before these three fixes it differed or failed in 3 of 59
  walks with `"none"`, 28 of 57 with `"exact"` and 36 of 38 with `"mindist"`.
  The `ecg0606` results (`"none"`, windows 100 and 120) are unchanged.
* **Changed:** with `"mindist"`, numerosity reduction can leave so few words
  that no candidate has a neighbour, and `find_discords_rra()` returns an
  empty data frame, as 1.3.3 did; it now warns when it finds no discord. On
  60 random walks (n = 300, w = 30, paa 4, alphabet 4, seed 0) 1.3.3 stopped
  with an error in 35 and returned an empty frame in 18; the development
  version returns a discord in 41 and an empty frame in 19, those 18 and one
  that the same-length rule in the first entry empties. At n = 600, w = 50,
  paa 6, alphabet 5, 1.3.3 stopped with an error in 7 and returned an empty
  frame in 53; it now returns a discord in those 7 and the same 53 empty
  frames.
* **Fixed:** `find_discords_hotsax()`, `find_discords_rra()`,
  `find_discords_brute_force()`, `sax_via_window()`, `series_to_wordbag()` and
  `manyseries_to_wordbag()` now check that `w_size` is between 1 and the series
  length, `paa_size` between 1 and `w_size`, and `a_size` between 2 and 20, and
  stop with an error that names the argument. A window longer than the series
  used to read past the end of the buffer and fail with an unrelated error;
  `find_discords_brute_force()` returned an empty data frame for `w_size` 0 or
  `length(ts) + 1`. An `NA` argument now gives "must not be NA"; 1.3.3 stopped
  with unrelated errors such as `cannot create std::vector larger than
  max_size()` or `'a_size' is invalid`, or returned an empty data frame; and `discords_num` below 1 or `NA` is an error in the
  three discord functions instead of an empty data frame. Non-integer values
  are still truncated (10.7 runs as 10), because Rcpp converts them before the
  check.
* **Fixed, results change on arm64:** compilers that fuse a multiply and an add
  into one fused multiply-add (FMA), which rounds once instead of twice, made
  arm64 builds disagree with x86-64 and with jmotif-sax (Java) in the last bit
  of a distance, and then in the discord itself. Apple clang fuses the
  `res = res + d * d` sum of the HOT-SAX and brute-force distance. On 62 test
  series (a saxpy#32 reproducer, 40 tiled patterns with one bump, 20 random
  walks, a tie), a macOS arm64 build differed in 40 of 248 brute-force and
  HOT-SAX searches: in 28 the NN distance changed by one ulp, and in 12 the
  first discord moved, 143 to 141, 128 to 129 and 150 to 159, in brute force
  and HOT-SAX alike, while its NN distance kept its bits. Each time two windows
  lie within one ulp and the fused sum swaps them. RRA's NN distance differed
  in 4 of the 62 RRA searches. gcc 15.2 on Linux arm64 moved the same three
  discords, changed the NN distance in 13 more series and in 13 RRA searches,
  and changed the distance-call count HOT-SAX reports in 30 of 186 searches;
  Apple clang changed that count in 33. The loop has had this form since 1.0.2,
  in `euclidean_dist()`, which HOT-SAX called, and `early_abandoned_dist()`,
  which brute force called. Brute force compared raw windows until 1.3.0.
  HOT-SAX compared raw windows in 1.0.2, z-normalized windows in 1.0.3 to
  1.1.1, and raw windows again in 1.2.0 and 1.2.1 (from 532d16c, September
  2022).
  1.3.0 (84656f8) moved both to `_early_abandoned_dist()` on z-normalized
  windows and aligned their conventions with jmotif-sax's, which made x86-64
  agree with Java, so arm64 builds have disagreed with Java on such near ties
  from 1.3.0 to 1.3.3. Whether HOT-SAX in 1.0.3 to 1.1.1 agreed with Java was
  not measured. The package's C++
  code no longer contracts floating-point operations: each product sits in its
  own statement, which clang does not fuse by default, and gcc, which fuses
  across statements on arm64, compiles the package's code with
  `#pragma GCC optimize ("fp-contract=off")`. clang also gets
  `#pragma clang fp contract(off)`, so a product written back into a sum is not
  fused either. Both pragmas sit in `jmotif.h` behind `JMOTIF_BUILDING`, which
  `src/Makevars` defines, so they do not reach a package that includes
  `jmotif.h` through `LinkingTo: jmotif`. Without contraction, Apple clang and
  gcc 15.2 on arm64 matched x86-64 in 310 of 310 searches (brute force, HOT-SAX
  with three seeds, RRA), and gcc's HOT-SAX call counts matched in all 186. A
  new test checks the three moved discords, and the NN distances of brute force
  and RRA on one random walk. The same fusion sat in RRA's distances,
  `cosine_sim()`, `euclidean_dist()`, `early_abandoned_dist()` and the standard
  deviation of z-normalization, which no longer fuse either. Results on x86-64
  with default flags do not change: gcc emits no FMA there. Builds with FMA
  enabled, such as `-march=native` on a CPU with FMA, fused in `cosine_sim()`
  and RRA, and `cosine_sim()` results change by one or two ulps (2 of 20 CBF
  test series); their discords do not change on the 62 series. (Correction,
  2026-12-05: this entry said a macOS build "differed in the NN distance of 40
  of 248 searches, and in 12 the first discord moved"; the 12 searches whose
  discord moved kept their NN bits. It said the loop had been there "since at
  least 1.0.3, so every arm64 build so far is affected", without saying that
  arm64 builds disagree with Java only from 1.3.0. It said "Results on x86-64 do
  not change" without the exception for builds with FMA enabled.)

* **Docs:** the README's `span_cache_mb` table (section 9.0) now comes from
  `tools/span_budget.R`, which times `find_discords_rra()` on `dutch_power_demand` at
  each budget (seed 0, best of 5), checks that every budget finds the same discords, and
  rewrites the README block. The new run matches the old table within 0.3 s.
  `tools/` is excluded from the package tarball.

# jmotif 1.3.3

* **Fixed:** `find_discords_hotsax()` and `find_discords_brute_force()` now consider
  the last window (start `n - w`), which was skipped both as a candidate and as a
  nearest neighbour. Results now match saxpy's exact brute force on 300 random-walk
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
* HOT-SAX and brute-force discord discovery now measure the nearest-neighbour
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
* Fixed blocking C++ issues with RcppArmaddillo 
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
