# An infinite value in a raw series is an error, raised before NaN imputation, at every
# entry point that imputes. jmotif-sax (Java) and saxpy give the same message with the
# index counted from 0. Up to 1.3.3 an infinite value passed: its windows z-normalized to
# zeros, or series_to_string() mapped Inf to the top letter and stopped on -Inf with
# "'idx' is out of range [1, 26]".

set.seed(7)
x <- cumsum(rnorm(100))
x_inf <- x
x_inf[40] <- Inf
x_ninf <- x
x_ninf[1] <- -Inf

test_that("interpolate_nan() rejects an infinite value before imputing", {
  expect_error(interpolate_nan(c(Inf, NaN, 3)), "series must be finite, got Inf at index 1",
               fixed = TRUE)
  expect_error(interpolate_nan(c(1, NA, 2, -Inf, Inf)),
               "series must be finite, got -Inf at index 4", fixed = TRUE)
  # checked before the all-NaN error
  expect_error(interpolate_nan(c(NaN, Inf)), "series must be finite, got Inf at index 2",
               fixed = TRUE)
  # finite values next to a gap are not affected
  expect_identical(interpolate_nan(c(-1e300, NA, 1e300)), c(-1e300, 0, 1e300))
})

test_that("a gap whose interpolation overflows is an error at the filled position", {
  # x[i1] - x[i0] exceeds the largest double; the filled value used to be Inf or -Inf
  expect_error(interpolate_nan(c(1.7e308, NA, -1.7e308)),
               "series must be finite, got -Inf at index 2", fixed = TRUE)
  expect_error(interpolate_nan(c(-1e308, NA, 1e308)),
               "series must be finite, got Inf at index 2", fixed = TRUE)
  # the product (1.5e308 - 0) * 2 overflows before the division, though the exact value at
  # index 3 is 7.5e307; jmotif-sax#55 gives the same error at index 2 (counted from 0)
  expect_error(interpolate_nan(c(0, NA, NA, NA, 1.5e308)),
               "series must be finite, got Inf at index 3", fixed = TRUE)
  # the first gap is ordinary; the first value of the second gap overflows
  expect_error(interpolate_nan(c(1, NA, 2, -1.7e308, NaN, NA, 1.7e308)),
               "series must be finite, got Inf at index 5", fixed = TRUE)
  expect_error(sax_via_window(c(sin(1:50), 1.7e308, NA, -1.7e308, sin(1:50)), 10, 4, 4,
                              "none", 0.01),
               "series must be finite, got -Inf at index 52", fixed = TRUE)
  m <- rbind(sin(1:10), c(sin(1:4), 1.7e308, NA, NA, -1.7e308, sin(1:2)))
  expect_error(manyseries_to_wordbag(m, 5, 2, 3, "none", 0.01),
               "series must be finite, got -Inf at index 6 in row 2 of 'data'", fixed = TRUE)
  # the same values with no gap between them are kept
  expect_identical(interpolate_nan(c(1.7e308, -1.7e308)), c(1.7e308, -1.7e308))
})

test_that("every entry point that takes a raw series rejects Inf and -Inf", {
  m <- rbind(x, x_inf)
  for (s in list(list(x_inf, "Inf at index 40"), list(x_ninf, "-Inf at index 1"))) {
    msg <- paste("series must be finite, got", s[[2]])
    y <- s[[1]]
    expect_error(sax_via_window(y, 20, 4, 4, "none", 0.01), msg, fixed = TRUE)
    expect_error(sax_by_chunking(y, 10, 4, 0.01), msg, fixed = TRUE)
    expect_error(series_to_wordbag(y, 20, 4, 4, "none", 0.01), msg, fixed = TRUE)
    expect_error(find_discords_brute_force(y, 20, 1, 0.01), msg, fixed = TRUE)
    expect_error(find_discords_hotsax(y, 20, 4, 4, 0.01, 1), msg, fixed = TRUE)
    expect_error(find_discords_rra(y, 20, 4, 4, "none", 0.01, 1), msg, fixed = TRUE)
    expect_error(series_to_string(y, 4), msg, fixed = TRUE)
    expect_error(series_to_chars(y, 4), msg, fixed = TRUE)
  }
  expect_error(manyseries_to_wordbag(m, 20, 4, 4, "none", 0.01),
               "series must be finite, got Inf at index 40 in row 2 of 'data'", fixed = TRUE)
})

test_that("series_to_string() and series_to_chars() impute NaN and NA", {
  # both stopped with "'idx' is out of range [1, 26]" on NaN, NA and -Inf
  expect_identical(series_to_string(c(-1, NaN, 1), 3), series_to_string(c(-1, 0, 1), 3))
  expect_identical(series_to_string(c(-1, NaN, 1), 3), "abc")
  expect_identical(series_to_chars(c(NA, 0, NA), 3), c("b", "b", "b"))
  expect_error(series_to_string(c(NA, NaN), 3), "'ts' holds only NaN or NA", fixed = TRUE)
  expect_identical(series_to_string(numeric(0), 3), "")
  expect_identical(series_to_string(-1e308, 3), "a")
})
