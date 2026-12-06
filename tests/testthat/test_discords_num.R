# Every discord search rejects a discords_num below 1 with one message, before it imputes
# the series, as jmotif-sax does. An all-NaN series, which cannot be imputed, gives the
# same message.

set.seed(7)
rw <- cumsum(rnorm(100))
all_nan <- rep(NaN, 100)

searches <- list(
  brute_force = function(x, k) find_discords_brute_force(x, 10L, k),
  hotsax = function(x, k) find_discords_hotsax(x, 10L, 4L, 4, 0.01, k),
  rra = function(x, k) find_discords_rra(x, 10L, 4L, 4, "none", 0.01, k)
)

test_that("a discord count below 1 is an error, before imputation", {
  for (name in names(searches)) {
    f <- searches[[name]]
    for (k in list(0L, -1L, 0, -1)) {
      m <- paste0("'discords_num' must be at least 1, got ", as.integer(k))
      expect_error(f(rw, k), m, fixed = TRUE, info = name)
      expect_error(f(all_nan, k), m, fixed = TRUE, info = name)
    }
    expect_error(f(rw, NA), "'discords_num' must not be NA", fixed = TRUE, info = name)
  }
})

test_that("a discord count of 1 still finds one discord", {
  for (name in names(searches)) {
    expect_equal(nrow(searches[[name]](rw, 1L)), 1L, info = name)
  }
})
