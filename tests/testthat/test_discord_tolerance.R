# A discord whose nearest-neighbour distance is below 1e-9 is round-off between two
# copies of one pattern, so it is not reported, and the search stops there. jmotif-sax
# (Java) and saxpy use the same tolerance. Up to 1.3.3 only an exact 0 stopped the
# search, and a repeated sine gave discords at distances near 3e-14.

sine <- sin(2 * pi * (0:599) / 50)
bump <- sine
bump[301:310] <- bump[301:310] + 1.5

test_that("a repeated sine has no discord in brute force and HOT-SAX", {
  # both give RRA's warning; they used to return the empty data frame silently
  expect_warning(bf <- find_discords_brute_force(sine, 50, 3, 0.01, seed = 1),
                 "find_discords_brute_force() found no discord: no candidate has a distance of at least 1e-9 to a neighbour outside its exclusion band",
                 fixed = TRUE)
  expect_warning(hs <- find_discords_hotsax(sine, 50, 4, 4, 0.01, 3, seed = 1),
                 "find_discords_hotsax() found no discord: no candidate has a distance of at least 1e-9 to a neighbour outside its exclusion band",
                 fixed = TRUE)
  expect_equal(nrow(bf), 0L)
  expect_equal(nrow(hs), 0L)
  expect_named(bf, c("nn_distance", "position", "distance_calls"))
  expect_named(hs, c("nn_distance", "position", "distance_calls"))
})

test_that("the search stops at the first round-off discord and keeps the earlier ones", {
  bf <- find_discords_brute_force(bump, 50, 3, 0.01, seed = 1)
  hs <- find_discords_hotsax(bump, 50, 4, 4, 0.01, 3, seed = 1)
  expect_equal(bf$position, c(256L, 306L))
  expect_equal(hs$position, c(256L, 306L))
  # the literal is rounded to 7 significant digits
  expect_equal(bf$nn_distance, c(3.326142, 2.891207), tolerance = 1e-6)
  expect_identical(hs$nn_distance, bf$nn_distance)
})

test_that("RRA leaves out round-off discords", {
  d <- find_discords_rra(sine, 50, 4, 4, "none", 0.01, 3, seed = 1)
  expect_equal(nrow(d), 1L)
  expect_true(all(d$nn_distance >= 1e-9))
  d <- find_discords_rra(bump, 50, 4, 4, "none", 0.01, 3, seed = 1)
  expect_equal(d$start, c(258L, 0L, 310L))
})
