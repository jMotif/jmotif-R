# RRA candidates include the zero-coverage runs: stretches of the series that no
# grammar rule covers. These tests compare the top discord with the exhaustive
# search in helper-rra-oracle.R.

rra_matches_reference <- function(ts, w, p, a, nr) {
  ref <- rra_top_reference(ts, w, p, a, nr)
  got <- find_discords_rra(ts, w, p, a, nr, 0.01, 1L, seed = 1L)
  expect_equal(ref$ties, 1L)
  expect_equal(got$start[1], ref$start)
  expect_equal(got$end[1], ref$end)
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
  # seed 16: the uncovered tail [287, 300) is the top discord
  set.seed(16)
  ts <- cumsum(rnorm(300))
  rra_matches_reference(ts, 30, 4, 4, "none")
  expect_equal(find_discords_rra(ts, 30, 4, 4, "none", 0.01, 1L, seed = 1L)$end, 300L)

  # a sine wave with a random-walk tail
  y <- sin(2 * pi * (1:600) / 50)
  set.seed(3)
  y[541:600] <- y[541:600] + cumsum(rnorm(60, 0, 0.3))
  d <- find_discords_rra(y, 50, 4, 4, "exact", 0.01, 1L, seed = 1L)
  expect_equal(d$rule_id, -1L)
  expect_equal(d$end, 600L)
})

test_that("RRA does not report a discord without a nearest neighbour", {
  # the only rule's interval had no neighbour outside its exclusion band, and
  # was reported with nn_distance = DBL_MAX
  set.seed(6)
  ts <- cumsum(rnorm(40))
  d <- find_discords_rra(ts, 10, 4, 4, "none", 0.01, 3L, seed = 1L)
  expect_true(all(d$nn_distance < .Machine$double.xmax))
  rra_matches_reference(ts, 10, 4, 4, "none")
})

test_that("RRA returns no discords when the first window holds an NA", {
  ts <- c(sin(1:29), NA, sin(31:100))
  expect_warning(d <- find_discords_rra(ts, 30, 4, 4, "none", 0.01, 3L))
  expect_equal(nrow(d), 0L)
  expect_named(d, c("rule_id", "start", "end", "length", "nn_distance", "distance_calls"))
})
