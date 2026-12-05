# The z-normalization threshold must be a finite number > 0. Up to 1.3.3 every value was
# accepted with no error or warning: at 0 or below a flat window (SD 0) passed the SD
# test and was divided by zero, at NaN every window was z-normalized, and at Inf every
# window came back unchanged. (The development version sent NaN and Inf to zeros.)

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

test_that("a threshold of 0, below 0, Inf, NaN or NA is an error", {
  bad <- list(list(0, "got 0"), list(-0, "got -0"), list(-0.01, "got -0.01"),
              list(-1, "got -1"), list(-Inf, "got -Inf"), list(Inf, "got Inf"),
              list(NaN, "got NaN"), list(NA_real_, "got NA"), list(NA, "got NA"))
  for (f in names(entry_points)) {
    param <- if (f == "znorm") "'threshold'" else "'n_threshold'"
    for (b in bad) {
      expect_error(entry_points[[f]](b[[1]]), paste0(param, " must be finite and > 0, ", b[[2]]),
                   fixed = TRUE, info = paste(f, b[[1]]))
    }
  }
})

test_that("the threshold is checked when passed by position or by name", {
  expect_error(znorm(ts, -0.5), "'threshold' must be finite and > 0, got -0.5", fixed = TRUE)
  expect_error(znorm(ts, threshold = Inf), "'threshold' must be finite and > 0, got Inf",
               fixed = TRUE)
  expect_error(find_discords_brute_force(ts, 10, 1, n_threshold = 0), "'n_threshold'")
  expect_error(find_discords_rra(ts, 10, 4, 4, "none", n_threshold = 0), "'n_threshold'")
})

test_that("the threshold is checked before an all-NA series is", {
  x <- rep(NA_real_, 40)
  mx <- rbind(x, x)
  na_series <- list(
    sax_via_window = function(t) sax_via_window(x, 10, 4, 4, "none", t),
    sax_by_chunking = function(t) sax_by_chunking(x, 4, 4, t),
    series_to_wordbag = function(t) series_to_wordbag(x, 10, 4, 4, "none", t),
    manyseries_to_wordbag = function(t) manyseries_to_wordbag(mx, 10, 4, 4, "none", t),
    find_discords_brute_force = function(t) find_discords_brute_force(x, 10, 1, t),
    find_discords_hotsax = function(t) find_discords_hotsax(x, 10, 4, 4, t, 1),
    find_discords_rra = function(t) find_discords_rra(x, 10, 4, 4, "none", t, 1)
  )
  for (f in names(na_series)) {
    expect_error(na_series[[f]](0.01), "holds only NaN or NA", info = f)
    expect_error(na_series[[f]](0), "'n_threshold' must be finite and > 0, got 0", fixed = TRUE,
                 info = f)
    expect_error(na_series[[f]](Inf), "'n_threshold' must be finite and > 0, got Inf",
                 fixed = TRUE, info = f)
  }
})

test_that("0.01, the smallest positive double and the largest double are accepted", {
  for (f in names(entry_points)) {
    expect_no_error(entry_points[[f]](0.01))
    # every window is below the largest double and maps to zeros, so no discord stands
    # out; RRA warns that it found none
    expect_no_error(suppressWarnings(entry_points[[f]](.Machine$double.xmax)))
  }
  expect_equal(znorm(c(1, 2, 3), .Machine$double.xmin), c(-1, 0, 1) / sqrt(2 / 3))
  expect_identical(znorm(ts, .Machine$double.xmax), rep(0, length(ts)))
})
