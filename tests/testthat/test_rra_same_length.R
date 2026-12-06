# A rule interval is an RRA candidate only if an interval of its length starts outside
# its exclusion zone [start - length, end). Without one, its nearest neighbour is a
# shorter or longer interval resampled to its length, and the distance is made up by the
# resampling. Zero-coverage runs (rule_id -1) stay candidates.

test_that("the longest rule interval of a sine is not a discord", {
  # 203-452 (249 points) was reported at 0.1417725: its zone [0, 452) leaves only
  # shorter intervals. [0, 51) remains: its closest interval of length 51 outside its
  # zone, 301-352, is one sample out of phase
  y <- sin(2 * pi * (0:599) / 50)
  d <- find_discords_rra(y, 50, 4, 4, "none", 0.01, 3, seed = 1)
  expect_equal(nrow(d), 1L)
  expect_false(203L %in% d$start)
  expect_identical(c(d$start, d$end), c(0L, 51L))
  expect_equal(d$nn_distance, 0.0179222, tolerance = 1e-6)
})

test_that("RRA equals the exhaustive search when numerosity reduction varies lengths", {
  # with "mindist" the occurrences of one rule differ in length; on these walks the
  # top discord was such an interval (66-100 and 232-268, rule intervals of 34 and 36 points)
  for (s in c(25, 28)) {
    set.seed(s)
    x <- cumsum(rnorm(300))
    ref <- rra_top_reference(x, 30, 4, 4, "mindist")
    d <- find_discords_rra(x, 30, 4, 4, "mindist", 0.01, 1, seed = 0)
    expect_equal(ref$ties, 1L, info = paste("seed", s))
    expect_identical(c(d$start, d$end), as.integer(c(ref$start, ref$end)),
                     info = paste("seed", s))
    expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9, info = paste("seed", s))
  }
})

test_that("a zero-coverage run without a twin of its length is still a candidate", {
  # the uncovered tail [294, 300) has no other interval of length 6 (test_rra_zero_runs.R)
  set.seed(17)
  ts <- cumsum(rnorm(300))
  d <- find_discords_rra(ts, 30, 4, 4, "none", 0.01, 1L, seed = 1L)
  expect_identical(c(d$rule_id, d$start, d$end), c(-1L, 294L, 300L))
})
