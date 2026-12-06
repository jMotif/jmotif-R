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
