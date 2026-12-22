# RRA candidates include the zero-coverage runs: stretches of the series that no
# grammar rule covers. These tests compare the top discord with the exhaustive
# search in helper-rra-oracle.R.

rra_matches_reference <- function(ts, w, p, a, nr) {
  ref <- rra_top_reference(ts, w, p, a, nr)
  got <- find_discords_rra(ts, w, p, a, nr, 0.01, 1L, seed = 1L)
  expect_equal(ref$ties, 1L)
  expect_equal(got$start[1], ref$start)
  expect_equal(got$end[1], ref$end)
  # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
  expect_equal(got$nn_distance[1], ref$nn_distance, tolerance = 1e-9)
}

test_that("RRA compares zero-coverage runs in series coordinates", {
  # With "exact" and "mindist" the zero runs' series positions used to be read
  # as SAX-token indexes: an out_of_range error (seeds 2 and 1) or a wrong
  # nearest neighbour (seed 20).
  for (s in c(2, 20)) {
    set.seed(s)
    rra_matches_reference(cumsum(rnorm(300)), 30, 4, 4, "exact")
  }
  for (s in c(1, 6)) {
    set.seed(s)
    rra_matches_reference(cumsum(rnorm(300)), 30, 4, 4, "mindist")
  }
})

test_that("RRA considers a zero-coverage run at the end of the series", {
  # seed 1: the uncovered tail [245, 300) is the top discord
  set.seed(1)
  ts <- cumsum(rnorm(300))
  rra_matches_reference(ts, 10, 6, 6, "none")
  expect_equal(find_discords_rra(ts, 10, 6, 6, "none", 0.01, 1L, seed = 1L)$end, 300L)

  # a sine wave with a random-walk tail (seed 3 now gives rule 13 at 198-444, as GrammarViz,
  # whose driver drops a tail run, does)
  y <- sin(2 * pi * (1:600) / 50)
  set.seed(4)
  y[541:600] <- y[541:600] + cumsum(rnorm(60, 0, 0.3))
  d <- find_discords_rra(y, 50, 4, 4, "exact", 0.01, 1L, seed = 1L)
  expect_equal(d$rule_id, -1L)
  expect_equal(d$end, 600L)
})

test_that("RRA drops a tail shorter than the window", {
  # seed 17's tail [294, 300) at w 30 was the top discord until a tail shorter than the
  # window was dropped; the top discord is now R18's 125-156 (literal rounded to 12 digits)
  set.seed(17)
  ts <- cumsum(rnorm(300))
  rra_matches_reference(ts, 30, 4, 4, "none")
  d <- find_discords_rra(ts, 30, 4, 4, "none", 0.01, 1L, seed = 1L)
  expect_identical(c(d$rule_id, d$start, d$end), c(18L, 125L, 156L))
  expect_equal(d$nn_distance, 0.151887706605, tolerance = 1e-9)
})

test_that("RRA does not report a discord without a nearest neighbour", {
  # the uncovered run 141-300 has no interval outside its exclusion band [0, 300); a
  # candidate without a neighbour used to be reported with nn_distance = DBL_MAX. (Seed 6,
  # 40 points, gives no discord since its start stretch of 7 points is no candidate.)
  set.seed(7)
  ts <- cumsum(rnorm(300))
  iv <- rra_candidates(ts, 10, 6, 6, "none")
  expect_true(any(iv$start == 141L & iv$end == 300L & !iv$rule))
  d <- find_discords_rra(ts, 10, 6, 6, "none", 0.01, 3L, seed = 1L)
  expect_equal(nrow(d), 3L)
  expect_true(all(d$nn_distance < .Machine$double.xmax))
  rra_matches_reference(ts, 10, 6, 6, "none")
})

test_that("RRA imputes an NA in the first window", {
  # 1.3.3 warned "encountered an Na and stopped processing at 29" and then failed with
  # std::bad_alloc; the development version returned no discord
  ts <- c(sin(1:29), NA, sin(31:100))
  d <- find_discords_rra(ts, 30, 4, 4, "none", 0.01, 3L, seed = 1L)
  expect_identical(d, find_discords_rra(interpolate_nan(ts), 30, 4, 4, "none", 0.01, 3L,
                                        seed = 1L))
  expect_named(d, c("rule_id", "start", "end", "length", "nn_distance", "distance_calls"))
})

test_that("RRA stops when the best discord has an exact copy elsewhere", {
  # a periodic series: every candidate that has an interval of its length outside its
  # exclusion zone has an exact copy, at a distance below 1e-9, so there is no discord.
  # (The one discord reported before was a rule interval with no interval of its length
  # outside its zone; see test_rra_same_length.R.)
  ts <- rep(sin(2 * pi * (1:50) / 50) + 0.3 * sin(2 * pi * (1:50) / 7), 8)
  expect_warning(d <- find_discords_rra(ts, 40, 4, 4, "none", 0.01, 3L, seed = 1L),
                 "found no discord")
  expect_equal(nrow(d), 0L)
})

test_that("RRA warns when it finds no discord", {
  # one candidate covering the series, with no neighbour
  set.seed(9)
  ts <- cumsum(rnorm(300))
  expect_warning(d <- find_discords_rra(ts, 30, 4, 4, "mindist", 0.01, 3L, seed = 1L),
                 "found no discord")
  expect_equal(nrow(d), 0L)
})

test_that("RRA warns on a series of one SAX word", {
  # a constant series under "exact" is one word: the grammar has no rule, and the whole
  # series is one uncovered run with no other candidate to compare it with
  expect_warning(d <- find_discords_rra(rep(1, 50), 10, 4, 4, "exact", 0.01, 1),
                 "found no discord")
  expect_equal(nrow(d), 0L)
})
