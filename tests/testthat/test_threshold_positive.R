# The z-normalization threshold must be a number > 0. Up to 1.3.3 every value was
# accepted: at 0 or below a flat window (SD 0) passed the SD test and was divided by
# zero, and a NaN threshold sent every window to zeros, with no error or warning.

set.seed(42)
ts <- cumsum(rnorm(100))
m <- matrix(cumsum(rnorm(300)), nrow = 3)

# each entry point as a function of the threshold alone
entry_points <- list(
  znorm = function(t) znorm(ts, t),
  sax_via_window = function(t) sax_via_window(ts, 10, 4, 4, "none", t),
  sax_by_chunking = function(t) sax_by_chunking(ts, 4, 4, t),
  series_to_wordbag = function(t) series_to_wordbag(ts, 10, 4, 4, "none", t),
  manyseries_to_wordbag = function(t) manyseries_to_wordbag(m, 10, 4, 4, "none", t),
  find_discords_brute_force = function(t) find_discords_brute_force(ts, 10, 1, t),
  find_discords_hotsax = function(t) find_discords_hotsax(ts, 10, 4, 4, t, 1),
  find_discords_rra = function(t) find_discords_rra(ts, 10, 4, 4, "none", t, 1)
)

test_that("a threshold of 0, below 0, NaN or NA is an error", {
  bad <- list(list(0, "got 0"), list(-0, "got -0"), list(-0.01, "got -0.01"),
              list(-1, "got -1"), list(-Inf, "got -Inf"), list(NaN, "got NaN"),
              list(NA_real_, "got NA"), list(NA, "got NA"))
  for (f in names(entry_points)) {
    param <- if (f == "znorm") "'threshold'" else "'n_threshold'"
    for (b in bad) {
      expect_error(entry_points[[f]](b[[1]]), paste0(param, " must be > 0, ", b[[2]]),
                   fixed = TRUE, info = paste(f, b[[1]]))
    }
  }
})

test_that("the threshold is checked when passed by position or by name", {
  expect_error(znorm(ts, -0.5), "'threshold' must be > 0, got -0.5", fixed = TRUE)
  expect_error(find_discords_brute_force(ts, 10, 1, n_threshold = 0), "'n_threshold'")
  expect_error(find_discords_rra(ts, 10, 4, 4, "none", n_threshold = 0), "'n_threshold'")
})

test_that("the threshold is checked even when no window is z-normalized", {
  # An NA at the end of the first window stops the sliding window before it
  # z-normalizes anything, so only the entry-point check can reject the threshold.
  x <- c(sin(1:9), NA, sin(1:30))
  mx <- rbind(x, x)
  no_window <- list(
    sax_via_window = function(t) sax_via_window(x, 10, 4, 4, "none", t),
    series_to_wordbag = function(t) series_to_wordbag(x, 10, 4, 4, "none", t),
    manyseries_to_wordbag = function(t) manyseries_to_wordbag(mx, 10, 4, 4, "none", t),
    find_discords_rra = function(t) find_discords_rra(x, 10, 4, 4, "none", t, 1)
  )
  for (f in names(no_window)) {
    expect_equal(NROW(suppressWarnings(no_window[[f]](0.01))), 0, info = f)
    expect_error(no_window[[f]](0), "'n_threshold' must be > 0, got 0", fixed = TRUE, info = f)
  }
})

test_that("0.01 and Inf are accepted", {
  for (f in names(entry_points)) {
    expect_no_error(entry_points[[f]](0.01))
    # Inf: every window is below the threshold and maps to zeros, so no discord stands
    # out; the discord finders may warn that they found none
    expect_no_error(suppressWarnings(entry_points[[f]](Inf)))
  }
  expect_identical(znorm(ts, Inf), rep(0, length(ts)))
  expect_equal(unique(unlist(sax_via_window(ts, 10, 4, 4, "none", Inf))), "cccc")
  expect_equal(unlist(sax_by_chunking(ts, 4, 3, Inf), use.names = FALSE), rep("b", 4))
  expect_equal(znorm(c(1, 2, 3), .Machine$double.xmin), c(-1, 0, 1) / sqrt(2 / 3))
})
