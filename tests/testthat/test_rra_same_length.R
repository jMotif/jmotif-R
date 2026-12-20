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
  # the literal is rounded to 6 significant digits
  expect_equal(d$nn_distance, 0.0179222, tolerance = 1e-6)
})

test_that("RRA equals the exhaustive search when numerosity reduction varies lengths", {
  # with "mindist" the occurrences of one rule differ in length; on these walks the
  # top discord is such an interval: 16-58 of R2 (occurrences of 42 and 48 points) and
  # 14-55 of R1 (41 and 51). (Seeds 25 and 28, used up to 1.4.0, no longer showed it:
  # their top discords were already the uncovered runs 0-66 and 0-184.)
  top <- list("280" = c(2L, 16L, 58L), "414" = c(1L, 14L, 55L))
  for (s in c(280, 414)) {
    set.seed(s)
    x <- cumsum(rnorm(300))
    ref <- rra_top_reference(x, 30, 4, 4, "mindist")
    d <- find_discords_rra(x, 30, 4, 4, "mindist", 0.01, 1, seed = 0)
    expect_equal(ref$ties, 1L, info = paste("seed", s))
    expect_identical(c(d$rule_id, d$start, d$end), top[[as.character(s)]], info = paste("seed", s))
    expect_identical(c(d$start, d$end), as.integer(c(ref$start, ref$end)),
                     info = paste("seed", s))
    # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
    expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9, info = paste("seed", s))
  }
})

test_that("a zero-coverage run without a twin of its length is still a candidate", {
  # the uncovered tail [245, 300) has no other interval of length 55 (test_rra_zero_runs.R)
  set.seed(1)
  ts <- cumsum(rnorm(300))
  d <- find_discords_rra(ts, 10, 6, 6, "none", 0.01, 1L, seed = 1L)
  expect_identical(c(d$rule_id, d$start, d$end), c(-1L, 245L, 300L))
})

test_that("a same-length interval that starts at the candidate's end makes it eligible", {
  # The zone of R1's 8-33 is [0, 33), half-open. The only other interval of length 25,
  # the uncovered run 33-58, starts exactly at 33, outside the zone, so 8-33 is a
  # candidate, and the top discord. Read as closed, the zone would exclude it, and RRA
  # would report 33-58. (Seed 361, used up to 1.4.0, lost the example: R1's interval is
  # now 104-137, and its twin of length 33, 167-200, starts well after its end.)
  set.seed(342)
  x <- cumsum(rnorm(200))
  iv <- rra_candidates(x, 20, 4, 4, "mindist")
  len <- iv$end - iv$start
  expect_identical(iv$start[len == 25], c(8L, 33L))
  ref <- rra_top_reference(x, 20, 4, 4, "mindist")
  expect_equal(ref$ties, 1L)
  d <- find_discords_rra(x, 20, 4, 4, "mindist", 0.01, 1L, seed = 1L)
  expect_identical(c(d$rule_id, d$start, d$end), c(1L, 8L, 33L))
  # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
})

test_that("the warning for an empty result names both reasons", {
  # R1's two intervals (0-39 and 33-101) differ in length, and no interval starts outside
  # the zone [0, 300) of the uncovered run 101-300: no candidate is eligible
  set.seed(51)
  x <- cumsum(rnorm(300))
  expect_warning(d <- find_discords_rra(x, 30, 4, 4, "mindist", 0.01, 3L, seed = 1L),
                 paste("find_discords_rra() found no discord: no candidate is eligible, or",
                       "none has a distance of at least 1e-9 to a neighbour outside its",
                       "exclusion band"), fixed = TRUE)
  expect_equal(nrow(d), 0L)
})
