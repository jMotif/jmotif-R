# RRA compares a candidate with every interval that starts outside its exclusion zone,
# [start - length, end). Up to 1.3.3 its random phase also skipped every interval that
# shared a start with a same-rule occurrence it had compared, including intervals of other
# rules and lengths, so it could miss the true nearest neighbour and overstate the
# distance. The reference is the exhaustive search in helper-rra-oracle.R.

test_that("an interval that shares a start with a same-rule occurrence is compared", {
  # 164-185's nearest neighbour is 34-60 (0.182527), which shares start 34 with another
  # candidate; RRA skipped it and reported 164-185, with nn 0.2041668 in 1.3.3
  set.seed(3)
  x <- cumsum(rnorm(200))
  d <- find_discords_rra(x, 20, 3, 3, "none", 0.01, 1, seed = 0)
  ref <- rra_top_reference(x, 20, 3, 3, "none")
  expect_equal(ref$ties, 1L)
  expect_equal(c(d$start, d$end), c(116L, 137L))
  expect_equal(c(d$start, d$end), c(ref$start, ref$end))
  # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
  # the literal is rounded to 6 significant digits
  expect_equal(d$nn_distance, 0.200157, tolerance = 1e-6)
})

test_that("RRA's top discord equals the exhaustive search on 100 random walks", {
  skip_on_cran()  # about 10 seconds
  for (s in 1:100) {
    set.seed(s)
    x <- cumsum(rnorm(200))
    d <- find_discords_rra(x, 20, 3, 3, "none", 0.01, 1, seed = 0)
    ref <- rra_top_reference(x, 20, 3, 3, "none")
    if (ref$ties > 1) next
    expect_equal(c(d$start, d$end), c(ref$start, ref$end), info = paste("seed", s))
    # the reference adds the squares with R's sum(), not the search's C++ loop, so the last bits may differ
    expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9, info = paste("seed", s))
  }
})
