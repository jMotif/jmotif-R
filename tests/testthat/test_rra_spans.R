test_that("a NaN standard deviation zeros both raw and PAA spans", {
  ts <- rep(1.7e308, 4)
  for (len in c(4L, 2L)) {
    expect_identical(jmotif:::.rra_span_values(ts, len, 0.01), numeric(len))
  }
})

test_that("the span cache respects its budget in MiB", {
  # Three distinct 80-byte entries (64 bytes plus two doubles), then a repeat.
  cached <- function(mb) jmotif:::.rra_cached(1:6, c(0L, 2L, 4L, 0L), 2L, 0.01, mb)
  expect_identical(cached(200 / 2^20), c(TRUE, TRUE, FALSE, TRUE))
  expect_identical(cached(160 / 2^20), c(TRUE, TRUE, FALSE, TRUE))
  expect_identical(cached(0), rep(FALSE, 4))

  # A single entry exactly fills 1 MiB. One more double puts it over budget.
  for (len in c(131064L, 131065L)) {
    expect_identical(jmotif:::.rra_cached(seq_len(len), 0L, len, 0.01, 1), len == 131064L)
  }
})
