# NaN and NA are imputed by linear interpolation before any other work, by the rule
# jmotif-sax (Java) and saxpy share. Up to 1.3.3 an NA stopped the sliding window with a
# warning, and a NaN z-normalized its windows to zeros (since the development version)
# or to NaN (1.3.3).

# The shared rule, evaluated in R in the order the C++ code uses:
# x[i0] + ((x[i1] - x[i0]) * (k - i0)) / (i1 - i0)
ref_impute <- function(x) {
  ok <- which(!is.na(x))  # is.na() is TRUE for NaN too
  stopifnot(length(ok) > 0)
  y <- x
  y[seq_len(ok[1] - 1)] <- x[ok[1]]
  last <- ok[length(ok)]
  if (last < length(x)) y[(last + 1):length(x)] <- x[last]
  for (j in seq_along(ok)[-1]) {
    i0 <- ok[j - 1]
    i1 <- ok[j]
    if (i1 - i0 > 1) {
      for (k in (i0 + 1):(i1 - 1)) {
        y[k] <- x[i0] + (x[i1] - x[i0]) * (k - i0) / (i1 - i0)
      }
    }
  }
  y
}

test_that("interior runs lie on the line between their neighbours", {
  expect_identical(interpolate_nan(c(1, NA, NA, 4)), c(1, 2, 3, 4))
  expect_identical(interpolate_nan(c(0, NaN, 1)), c(0, 0.5, 1))
  x <- c(0.1, NA, NaN, 0.7, 2, NA, -3.3, NA, NA, NA, 1e-3)
  expect_identical(interpolate_nan(x), ref_impute(x))
  # the order of operations matters in the last bit: computing (k - i0) / (i1 - i0)
  # first gives another value here
  x <- c(0.3, NA, NA, 0.9)
  expect_identical(interpolate_nan(x)[3], 0.3 + (0.9 - 0.3) * 2 / 3)
  expect_false(interpolate_nan(x)[3] == 0.3 + (0.9 - 0.3) * (2 / 3))
})

test_that("leading and trailing runs take the nearest value", {
  expect_identical(interpolate_nan(c(NA, NaN, 2, 3, NA)), c(2, 2, 2, 3, 3))
  expect_identical(interpolate_nan(c(NA, 5, NA)), c(5, 5, 5))
  expect_identical(interpolate_nan(c(NA, NA, 7)), c(7, 7, 7))
  expect_identical(interpolate_nan(7), 7)
})

test_that("a series of NaN and NA only is an error", {
  expect_error(interpolate_nan(c(NA, NaN, NA)), "'ts' holds only NaN or NA", fixed = TRUE)
  expect_error(interpolate_nan(NA_real_), "'ts' holds only NaN or NA", fixed = TRUE)
  expect_identical(interpolate_nan(numeric(0)), numeric(0))
})

test_that("values that are not NaN or NA are kept, and the input is not modified", {
  # an infinite value is an error (test_finite.R); it used to be kept
  x <- c(1, -1e308, 1e308, 3)
  expect_identical(interpolate_nan(x), x)
  x <- c(1, NA, 3)
  y <- interpolate_nan(x)
  expect_identical(y, c(1, 2, 3))
  expect_true(is.na(x[2]))
  set.seed(3)
  z <- rnorm(500)
  expect_identical(interpolate_nan(z), z)
})

test_that("random runs match the shared rule bit for bit", {
  set.seed(11)
  for (r in 1:200) {
    x <- cumsum(rnorm(60)) * 10^runif(1, -3, 3)
    for (run in seq_len(sample(1:5, 1))) {
      s <- sample(1:60, 1)
      x[s:min(60, s + sample(0:6, 1))] <- if (runif(1) < 0.5) NA else NaN
    }
    if (all(is.na(x))) next
    expect_identical(interpolate_nan(x), ref_impute(x), info = r)
  }
})

test_that("every entry point that takes a raw series imputes first", {
  set.seed(5)
  x <- cumsum(rnorm(200))
  x[c(1:3, 40, 41, 90:97, 150, 199:200)] <- NA
  x[120:122] <- NaN
  xi <- ref_impute(x)
  m <- rbind(x, rev(x))
  mi <- rbind(xi, rev(xi))
  expect_no_warning(sx <- sax_via_window(x, 20, 4, 4, "none", 0.01))
  expect_identical(sx, sax_via_window(xi, 20, 4, 4, "none", 0.01))
  expect_identical(length(sx), 181L)
  expect_identical(sax_by_chunking(x, 8, 4, 0.01), sax_by_chunking(xi, 8, 4, 0.01))
  expect_identical(series_to_wordbag(x, 20, 4, 4, "exact", 0.01),
                   series_to_wordbag(xi, 20, 4, 4, "exact", 0.01))
  expect_identical(manyseries_to_wordbag(m, 20, 4, 4, "exact", 0.01),
                   manyseries_to_wordbag(mi, 20, 4, 4, "exact", 0.01))
  expect_identical(find_discords_brute_force(x, 20, 2, 0.01, seed = 1),
                   find_discords_brute_force(xi, 20, 2, 0.01, seed = 1))
  expect_identical(find_discords_hotsax(x, 20, 4, 4, 0.01, 2, seed = 1),
                   find_discords_hotsax(xi, 20, 4, 4, 0.01, 2, seed = 1))
  expect_identical(find_discords_rra(x, 20, 4, 4, "none", 0.01, 2, seed = 1),
                   find_discords_rra(xi, 20, 4, 4, "none", 0.01, 2, seed = 1))
  # the caller's vector keeps its NA
  expect_identical(sum(is.na(x)), 19L)
})

test_that("every entry point rejects a series of NaN and NA only", {
  x <- rep(NA_real_, 50)
  x[10] <- NaN
  msg <- "holds only NaN or NA"
  expect_error(sax_via_window(x, 10, 4, 4, "none", 0.01), msg)
  expect_error(sax_by_chunking(x, 4, 4, 0.01), msg)
  expect_error(series_to_wordbag(x, 10, 4, 4, "none", 0.01), msg)
  expect_error(find_discords_brute_force(x, 10, 1, 0.01), msg)
  expect_error(find_discords_hotsax(x, 10, 4, 4, 0.01, 1), msg)
  expect_error(find_discords_rra(x, 10, 4, 4, "none", 0.01, 1), "'series' holds only NaN or NA",
               fixed = TRUE)
  m <- rbind(sin(1:50), x)
  expect_error(manyseries_to_wordbag(m, 10, 4, 4, "none", 0.01),
               "row 2 of 'data' holds only NaN or NA", fixed = TRUE)
})
