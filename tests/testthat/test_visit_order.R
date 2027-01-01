# The visit order of HOT-SAX, brute force and RRA is a Fisher-Yates shuffle over the raw
# output of std::mt19937 (visit_registry.cpp), which the C++ standard fixes. Equally frequent
# HOT-SAX words go in order of first occurrence and RRA rules in ascending id, not in hash-table
# order. Up to 1.3.3 the order came from std::shuffle and from std::unordered_map iteration,
# and the distance-call counts differed between libstdc++ (Linux) and libc++ (macOS).

test_that("the shuffle gives the permutations of an independent MT19937 Fisher-Yates", {
  # reference: a pure-Python MT19937 (init_genrand) with the same Fisher-Yates and rejection
  expect_identical(jmotif:::.fisher_yates_order(0L, 2L), c(1L, 0L))
  expect_identical(jmotif:::.fisher_yates_order(1L, 2L), c(0L, 1L))
  expect_identical(jmotif:::.fisher_yates_order(0L, 7L), c(6L, 2L, 1L, 0L, 5L, 3L, 4L))
  expect_identical(jmotif:::.fisher_yates_order(1L, 7L), c(3L, 2L, 1L, 6L, 4L, 5L, 0L))
  expect_identical(jmotif:::.fisher_yates_order(42L, 7L), c(3L, 4L, 0L, 2L, 6L, 5L, 1L))
  expect_identical(jmotif:::.fisher_yates_order(12345L, 7L), c(2L, 5L, 4L, 6L, 0L, 3L, 1L))
  expect_identical(jmotif:::.fisher_yates_order(0L, 100L)[1:10],
                   c(77L, 30L, 29L, 33L, 9L, 49L, 66L, 50L, 32L, 98L))
  expect_identical(jmotif:::.fisher_yates_order(5L, 1L), 0L)
  expect_identical(jmotif:::.fisher_yates_order(5L, 0L), integer(0))
})

test_that("an index above 2^31 uses rejection, as the reference does", {
  # 2^32 mod 3e9 = 1294967296: raw outputs of 3e9 or more are rejected (four of the first
  # eight for seed 0)
  expect_identical(jmotif:::.uniform_below_draws(0L, 3e9, 8L),
                   c(2357136044, 2546248239, 2588848963, 2340255427, 1819583497, 2678185683,
                     2774094101, 1650906866))
  expect_identical(jmotif:::.uniform_below_draws(0L, 2147483649, 8L),
                   c(1819583497, 1650906866, 1879422756, 1277901399, 243580376, 1171049868,
                     1646868794, 2051556033))
  expect_identical(jmotif:::.uniform_below_draws(7L, 4294967295, 4L),
                   c(327741615, 976413892, 3349725721, 1369975286))
  # 2^31 divides 2^32, so no draw is rejected, the last block included
  expect_identical(jmotif:::.uniform_below_draws(0L, 2147483648, 8L),
                   c(209652396, 398764591, 924231285, 1478610112, 441365315, 1537364731,
                     192771779, 1491434855))
  expect_identical(jmotif:::.uniform_below_draws(0L, 3, 8L), c(2, 0, 2, 0, 1, 0, 1, 1))
})

test_that("a range outside 1 to 2^32 - 1 is an error, not a division by zero", {
  draws <- getFromNamespace(".uniform_below_draws", "jmotif")
  msg <- "'range' must be a whole number from 1 to 4294967295, got "
  expect_error(draws(0L, 0, 1L), paste0(msg, "0"), fixed = TRUE)
  expect_error(draws(0L, 2^32, 1L), paste0(msg, "4.29497e+09"),
               fixed = TRUE)
  expect_error(draws(0L, -1, 1L), paste0(msg, "-1"), fixed = TRUE)
  expect_error(draws(0L, 2.5, 1L), paste0(msg, "2.5"), fixed = TRUE)
  expect_error(draws(0L, NaN, 1L), paste0(msg, "NaN"), fixed = TRUE)
  expect_identical(draws(0L, 1, 3L), c(0, 0, 0))
})

test_that("a seeded HOT-SAX search makes the pinned distance calls", {
  d <- find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5, seed = 42)
  expect_identical(d$position, c(430L, 318L, 2080L, 25L, 1198L))
  # 1.3.3 on Linux, with std::shuffle: 22603, 35318, 43282, 37534, 48876
  expect_identical(as.integer(d$distance_calls), c(22412L, 28527L, 34290L, 28379L, 44096L))
})

test_that("HOT-SAX takes its cuts from the alphabet size, not the PAA size", {
  d <- find_discords_hotsax(ecg0606[1:300], 20, 5, 4, 0.01, 1, seed = 0)
  expect_identical(d$distance_calls, 2740)
})

test_that("RRA makes the pinned distance calls, seeded or not", {
  d <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 4)
  expect_identical(d$start, c(431L, 318L, 18L, 1197L))
  # with std::default_random_engine and std::shuffle: 19489, 24381, 28584, 27232 on Linux
  expect_identical(d$distance_calls, c(14204L, 21896L, 29711L, 30861L))
  d <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 4, seed = 0)
  expect_identical(d$start, c(431L, 318L, 18L, 1197L))
  expect_identical(d$distance_calls, c(14278L, 22245L, 29921L, 29039L))
})

test_that("RRA compares a same-rule occurrence that starts at the zone end", {
  # such an occurrence lies outside the zone; skipping it changes no discord here, only
  # the distance calls
  set.seed(1)
  x <- cumsum(rnorm(300))
  d <- find_discords_rra(x, 20, 3, 3, "none", 0.01, 5, seed = 0)
  expect_identical(d$start, c(229L, 271L, 110L, 25L, 66L))
  expect_identical(d$distance_calls, c(1749L, 1517L, 1476L, 1517L, 1172L))
})

test_that("brute force makes the same number of distance calls for seeds -1 and 1", {
  for (seed in c(-1, 1)) {
    d <- find_discords_brute_force(ecg0606[1:600], 100, 2, seed = seed)
    expect_identical(d$distance_calls, c(161202, 104912))
  }
})
