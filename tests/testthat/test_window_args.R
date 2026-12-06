# Every function that slides a window checks w_size, paa_size and a_size against
# the series before touching it. A window longer than the series used to read
# past the end of the buffer (AddressSanitizer: hot-sax.cpp, sax.cpp).

set.seed(42)
ts <- cumsum(rnorm(100))
m <- matrix(cumsum(rnorm(300)), nrow = 3)

test_that("window size outside 1..length(ts) is an error", {
  for (w in c(150L, 101L, 0L, -5L)) {
    expect_error(find_discords_hotsax(ts, w, 4, 4, 0.01, 1), "'w_size'")
    expect_error(find_discords_rra(ts, w, 4, 4, "none", 0.01, 1), "'w_size'")
    expect_error(find_discords_rra(ts, w, 4, 4, "exact", 0.01, 1), "'w_size'")
    expect_error(series_to_wordbag(ts, w, 4, 4, "none", 0.01), "'w_size'")
    expect_error(manyseries_to_wordbag(m, w, 4, 4, "none", 0.01), "'w_size'")
    expect_error(find_discords_brute_force(ts, w, 1), "'w_size'")
  }
  # sax_via_window() gave "sliding window is longer than timeseries" for a window longer
  # than the series up to 1.3.3; it now gives the message the other functions give
  for (w in c(150L, 101L, 0L, -5L)) {
    expect_error(sax_via_window(ts, w, 4, 4, "none", 0.01),
                 paste0("'w_size' must be between 1 and the series length (100), got ", w),
                 fixed = TRUE)
  }
  expect_error(sax_via_window(numeric(0), 1L, 1, 3, "none", 0.01),
               "'w_size' must be between 1 and the series length (0), got 1", fixed = TRUE)
})

test_that("PAA and alphabet sizes are checked", {
  expect_error(find_discords_hotsax(ts, 10, 11, 4, 0.01, 1), "'paa_size'")
  expect_error(find_discords_rra(ts, 10, 0, 4, "none", 0.01, 1), "'paa_size'")
  expect_error(series_to_wordbag(ts, 10, 4, 1, "none", 0.01), "'a_size'")
  expect_error(sax_via_window(ts, 10, 4, 21, "none", 0.01), "'a_size'")
})

test_that("a window as long as the series is accepted", {
  expect_length(sax_via_window(ts, 100L, 4, 4, "none", 0.01), 1L)
  expect_equal(nrow(series_to_wordbag(ts, 100L, 4, 4, "none", 0.01)), 1L)
  expect_equal(sum(manyseries_to_wordbag(m, 100L, 4, 4, "none", 0.01)$counts), 3L)
})

test_that("NA arguments and discords_num < 1 are errors", {
  expect_error(find_discords_hotsax(ts, NA_integer_, 4, 4, 0.01, 1), "'w_size' must not be NA")
  expect_error(find_discords_rra(ts, 10, NA, 4, "none", 0.01, 1), "'paa_size' must not be NA")
  expect_error(series_to_wordbag(ts, 10, 4, NA_real_, "none", 0.01), "'a_size' must not be NA")
  expect_error(find_discords_brute_force(ts, NA, 1), "'w_size' must not be NA")
  for (k in list(0L, -1L)) {
    expect_error(find_discords_hotsax(ts, 10, 4, 4, 0.01, k), "'discords_num'")
    expect_error(find_discords_rra(ts, 10, 4, 4, "none", 0.01, k), "'discords_num'")
    expect_error(find_discords_brute_force(ts, 10, k), "'discords_num'")
  }
  expect_error(find_discords_rra(ts, 10, 4, 4, "none", 0.01, NA), "'discords_num' must not be NA")
})
