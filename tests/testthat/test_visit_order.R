# The visit order of HOT-SAX, brute force and RRA is a Fisher-Yates shuffle over the raw
# output of std::mt19937 (visit_registry.cpp), which the C++ standard fixes, so one seed gives
# one search trajectory, and these distance-call counts, on every platform. Up to 1.3.3 the
# order came from std::shuffle, and the counts differed between libstdc++ and libc++.

test_that("a seeded HOT-SAX search makes the same distance calls everywhere", {
  d <- find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5, seed = 42)
  expect_identical(d$position, c(430L, 318L, 2080L, 25L, 1198L))
  # 1.3.3 on Linux, with std::shuffle: 22603, 35318, 43282, 37534, 48876
  expect_identical(as.integer(d$distance_calls), c(22431L, 33677L, 39440L, 35434L, 47808L))
})

test_that("RRA makes the same distance calls everywhere, seeded or not", {
  d <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 4)
  expect_identical(d$start, c(431L, 318L, 18L, 1197L))
  # std::default_random_engine with std::shuffle gave 19489, 24381, 28584, 27232 on Linux
  expect_identical(d$distance_calls, c(19269L, 23670L, 26394L, 24852L))
  d <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 4, seed = 0)
  expect_identical(d$start, c(431L, 318L, 18L, 1197L))
  expect_identical(d$distance_calls, c(20253L, 25639L, 28792L, 26348L))
})
