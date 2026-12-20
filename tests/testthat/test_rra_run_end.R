# Under "exact" and "mindist" a SAX word stands for a run of windows, and a rule
# occurrence ends with the last window of its last word's run, as in jmotif-gi 2.2.0
# GIUtils.toTimeSeriesInterval. A zero-coverage stretch that starts at the first point or
# reaches the last one is a candidate only if it is at least max(2, paa_size) and w_size
# points long; an interior one needs max(2, paa_size). The first three tests call the
# functions find_discords_rra uses, on hand-made inputs.

test_that("a word's span ends with the last window of its run", {
  # words at windows 0, 3, 5, 9 and 12 of a 16-point series, window 4: the runs are
  # 0-2, 3-4, 5-8, 9-11 and 12 (the last window), so the spans end at 6, 8, 12, 15
  # and 16. Up to 1.4.0 they ended with the first window of the run: 4, 7, 9, 13, 16.
  expect_identical(jmotif:::.rra_run_ends(c(0L, 3L, 5L, 9L, 12L), 16L, 4L),
                   c(6L, 8L, 12L, 15L, 16L))
  # a last word whose run has several windows still ends at the end of the series
  expect_identical(jmotif:::.rra_run_ends(c(0L, 3L, 5L, 9L), 16L, 4L),
                   c(6L, 8L, 12L, 16L))
})

# a coverage curve of n points that is 0 on the given [start, end) stretches
uncovered <- function(n, ...) {
  cover <- rep(1L, n)
  for (s in list(...)) cover[(s[1] + 1):s[2]] <- 0L
  cover
}

test_that("a stretch at a series end is a candidate only if it is a window long", {
  # n 100, w 10, paa 4, so min_uncovered is 4: the stretches of 9 points at the start
  # and at the end are dropped, those of 10 kept. Up to 1.4.0 all four were kept.
  expect_identical(jmotif:::.rra_zero_runs(uncovered(100, c(0, 9), c(90, 100)), 4L, 10L),
                   data.frame(start = 90L, end = 100L))
  expect_identical(jmotif:::.rra_zero_runs(uncovered(100, c(0, 10), c(91, 100)), 4L, 10L),
                   data.frame(start = 0L, end = 10L))
  # paa 1 and w 1: an end stretch still needs max(2, paa_size) = 2 points
  expect_identical(jmotif:::.rra_zero_runs(uncovered(10, c(0, 1), c(9, 10)), 1L, 1L),
                   data.frame(start = integer(), end = integer()))
})

test_that("an interior stretch of min_uncovered points is a candidate when the window is longer", {
  # n 100, w 10, paa 4: the interior stretch 30-34 has min_uncovered = 4 points and is
  # kept, the interior 60-63 has 3 and is dropped, and the end stretches of 9 are dropped
  expect_identical(
    jmotif:::.rra_zero_runs(uncovered(100, c(0, 9), c(30, 34), c(60, 63), c(91, 100)), 4L, 10L),
    data.frame(start = 30L, end = 34L))
  # stretches one point away from either end are interior: 9 points are enough
  expect_identical(jmotif:::.rra_zero_runs(uncovered(100, c(1, 10), c(90, 99)), 4L, 10L),
                   data.frame(start = c(1L, 90L), end = c(10L, 99L)))
})

test_that("RRA compares a candidate with its rule's other occurrences over their whole spans", {
  # "exact", w 30: R3 occurs at 26-62, 80-115 and 169-201. The top discord, 169-201, has
  # its nearest neighbour in 80-115, at 0.1606289; ending the occurrences with the first
  # window of their last word, the search compared 80-113, at 0.157021.
  set.seed(19)
  x <- cumsum(rnorm(300))
  ref <- rra_top_reference(x, 30, 4, 4, "exact")
  expect_equal(ref$ties, 1L)
  d <- find_discords_rra(x, 30, 4, 4, "exact", 0.01, 1L, seed = 1L)
  expect_identical(c(d$rule_id, d$start, d$end), c(3L, 169L, 201L))
  # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
  expect_equal(d$nn_distance, rra_span_dist(x, 169, 201, 80, 115), tolerance = 1e-9)
})

# the top discord of set.seed(s); cumsum(rnorm(n)) with window w, paa 4 and alphabet 4
# (hardcoded), checked against the exhaustive search and pinned; the literal is rounded
# to 12 significant digits
expect_rra_top <- function(s, n, w, nr, rule_id, start, end, nn_distance) {
  set.seed(s)
  x <- cumsum(rnorm(n))
  ref <- rra_top_reference(x, w, 4, 4, nr)
  expect_equal(ref$ties, 1L, info = paste("seed", s))
  d <- find_discords_rra(x, w, 4, 4, nr, 0.01, 1L, seed = 1L)
  expect_identical(c(d$rule_id, d$start, d$end), c(rule_id, start, end), info = paste("seed", s))
  expect_equal(d$nn_distance, nn_distance, tolerance = 1e-9, info = paste("seed", s))
  # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9, info = paste("seed", s))
}

test_that("an interval that ends with the series' last word reaches the end of the series", {
  # R5's 176-200 ends with the last word. A mutant that ends the last word at its first
  # window would report the uncovered run 51-88; 1.4.0 reports R5's 162-185.
  expect_rra_top(470, 200, 20, "mindist", 5L, 176L, 200L, 0.242672954605)
  # the same mutant at the search site alone would compare R7's 201-234 with a
  # shortened last occurrence, at 0.12314649593
  expect_rra_top(696, 300, 30, "exact", 7L, 201L, 234L, 0.131556468105)
})

test_that("RRA keeps an end stretch of exactly a window", {
  # the trailing 270-300 and the leading 0-30, w 30
  expect_rra_top(851, 300, 30, "exact", -1L, 270L, 300L, 0.135588780158)
  expect_rra_top(139, 300, 30, "mindist", -1L, 0L, 30L, 0.247545173587)
})

test_that("RRA drops an end stretch one point shorter than the window", {
  # a mutant that kept them would report the leading 0-29 and the trailing 271-300
  # (w 30); 1.4.0 reports the uncovered runs 286-300 and 269-300
  expect_rra_top(235, 300, 30, "exact", 8L, 150L, 182L, 0.133758816306)
  expect_rra_top(469, 300, 30, "exact", 6L, 127L, 165L, 0.213302051886)
})
