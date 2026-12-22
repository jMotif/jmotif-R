# The exclusion zones, the non-overlap bound and the 1e-9 tolerance, checked against the
# exhaustive references in helper-discord-reference.R and helper-rra-oracle.R. On each
# random walk below, moving a zone or the bound by one point changes a reported discord:
# seeds 2 and 3 for the bound |i - j| >= w_size (brute force and HOT-SAX), 32 and 41 for
# the zone after a discord (brute force and HOT-SAX), 9 and 32 for RRA's zone.

walk <- function(s) {
  set.seed(s)
  cumsum(rnorm(200))
}

test_that("brute force and HOT-SAX equal the exhaustive search", {
  for (s in c(2, 3, 32, 41)) {
    x <- walk(s)
    ref <- discord_reference(x, 20, 3)
    bf <- find_discords_brute_force(x, 20, 3, 0.01, seed = 1)
    hs <- find_discords_hotsax(x, 20, 3, 3, 0.01, 3, seed = 1)
    expect_identical(bf$position, ref$position, info = paste("seed", s))
    expect_identical(hs$position, ref$position, info = paste("seed", s))
    # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
    expect_equal(bf$nn_distance, ref$nn_distance, tolerance = 1e-9, info = paste("seed", s))
    expect_identical(hs$nn_distance, bf$nn_distance, info = paste("seed", s))
  }
})

test_that("RRA's later discords equal the exhaustive search", {
  for (s in c(9, 32)) {
    x <- walk(s)
    ref <- rra_reference_k(x, 20, 3, 3, "none", 3)
    d <- find_discords_rra(x, 20, 3, 3, "none", 0.01, 3, seed = 0)
    expect_true(all(ref$ties == 1L), info = paste("seed", s))
    expect_identical(d$start, as.integer(ref$start), info = paste("seed", s))
    expect_identical(d$end, as.integer(ref$end), info = paste("seed", s))
    # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
    expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9, info = paste("seed", s))
  }
})

test_that("the tolerance is 1e-9", {
  # a repeated sine with a bump of eps at points 301 to 310: the bump's window has a
  # nearest-neighbour distance of about 3.74 * eps
  bumped <- function(eps) {
    y <- sin(2 * pi * (0:599) / 50)
    y[301:310] <- y[301:310] + eps
    y
  }
  small <- bumped(1e-10)  # about 3.7e-10: below 1e-9, not reported
  large <- bumped(1e-8)   # about 3.7e-8: reported
  expect_warning(d <- find_discords_brute_force(small, 50, 1, 0.01), "found no discord")
  expect_equal(nrow(d), 0L)
  expect_warning(d <- find_discords_hotsax(small, 50, 4, 4, 0.01, 1, seed = 1),
                 "found no discord")
  expect_equal(nrow(d), 0L)
  d <- find_discords_brute_force(large, 50, 1, 0.01)
  # the literal is rounded to 7 significant digits
  expect_equal(d$nn_distance, 3.739954e-08, tolerance = 1e-6)
  d <- find_discords_hotsax(large, 50, 4, 4, 0.01, 1, seed = 1)
  # the literal is rounded to 7 significant digits
  expect_equal(d$nn_distance, 3.739954e-08, tolerance = 1e-6)
})

test_that("RRA reports a discord that reaches the series end once", {
  # 106-200 ends at the last point; its zone, 12-200, leaves the starts below 12, and the
  # second discord is 0-59
  x <- walk(6)
  ref <- rra_reference_k(x, 10, 6, 6, "none", 2)
  d <- find_discords_rra(x, 10, 6, 6, "none", 0.01, 2, seed = 0)
  expect_true(all(ref$ties == 1L))
  expect_identical(d$start, c(106L, 0L))
  expect_identical(d$end, c(200L, 59L))
  expect_identical(d$start, as.integer(ref$start))
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
})

test_that("RRA's zone after a discord ends where the discord ends", {
  # the second discord, 49-61, starts at the end of the first, 23-49
  x <- walk(1)
  ref <- rra_reference_k(x, 20, 3, 3, "exact", 2)
  d <- find_discords_rra(x, 20, 3, 3, "exact", 0.01, 2, seed = 0)
  expect_true(all(ref$ties == 1L))
  expect_identical(d$start, c(23L, 49L))
  expect_identical(d$end, c(49L, 61L))
  expect_identical(d$start, as.integer(ref$start))
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
})

test_that("brute force's zone after a discord near the series start begins at 0", {
  # the second discord, 18, starts within a window of the series start: its zone is 0-57,
  # so the third discord is 135, not 0 or 17
  set.seed(4)
  x <- cumsum(rnorm(200))
  ref <- discord_reference(x, 40, 3)
  d <- find_discords_brute_force(x, 40, 3, 0.01, seed = 1)
  expect_identical(d$position, c(95L, 18L, 135L))
  expect_identical(d$position, ref$position)
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
})

test_that("RRA compares two uncovered runs one window long through the windows", {
  # 112-120 is an uncovered run of w_size points; the search compares it with another run
  # of w_size points through the z-normalized windows, which no other test reaches
  set.seed(607)
  x <- cumsum(rnorm(120))
  ref <- rra_reference_k(x, 8, 4, 3, "mindist", 1)
  d <- find_discords_rra(x, 8, 4, 3, "mindist", 0.01, 1, seed = 0)
  expect_identical(ref$ties, 1L)
  expect_identical(c(d$start, d$end), c(112L, 120L))
  expect_identical(d$start, as.integer(ref$start))
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
})
