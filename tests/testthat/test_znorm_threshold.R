# Below the threshold, or with a NaN standard deviation, z-normalization returns
# zeros, as jmotif-sax (Java) does. jmotif-R 1.3.3 returned the raw window.

pop_sd <- function(x) sqrt(mean((x - mean(x))^2))

test_that("flat windows z-normalize to zeros", {
  expect_identical(znorm(rep(5, 10), 0.01), rep(0, 10))
  expect_identical(znorm(rep(7.7, 100), 0.01), rep(0, 100))
  expect_identical(znorm(rep(-3.3, 7), 0.01), rep(0, 7))
  # a ramp 0 .. 0.005 has a population SD of 0.0017
  expect_identical(znorm(seq(0, 0.005, by = 0.001), 0.01), rep(0, 6))
})

test_that("flat windows give the middle letters", {
  flat <- rep(5, 12)
  expect_equal(unlist(sax_by_chunking(flat, 3, 3, 0.01), use.names = FALSE), rep("b", 3))
  expect_equal(unlist(sax_by_chunking(flat, 3, 4, 0.01), use.names = FALSE), rep("c", 3))
  expect_equal(unique(unlist(sax_via_window(flat, 6, 3, 3, "none", 0.01))), "bbb")
  expect_equal(unique(unlist(sax_via_window(flat, 6, 3, 4, "none", 0.01))), "ccc")
  expect_equal(unique(unlist(sax_via_window(flat, 6, 3, 5, "none", 0.01))), "ccc")
})

test_that("a window just above the threshold is z-normalized as usual", {
  x <- rep(c(-0.0101, 0.0101), 4)
  expect_gt(pop_sd(x), 0.01)
  # znorm() and the R expression divide in another order, so the last bits may differ
  expect_equal(znorm(x, 0.01), (x - mean(x)) / pop_sd(x), tolerance = 1e-12)
  # (x - mean) / sd is -1 and 1 only up to round-off
  expect_equal(znorm(x, 0.01), rep(c(-1, 1), 4), tolerance = 1e-12)
  y <- rep(c(-0.0099, 0.0099), 4)
  expect_identical(znorm(y, 0.01), rep(0, 8))
})

test_that("NaN, NA and infinite windows z-normalize to zeros", {
  expect_identical(znorm(c(1, NaN, 3), 0.01), rep(0, 3))
  expect_identical(znorm(c(1, NA, 3), 0.01), rep(0, 3))
  expect_identical(znorm(c(1, Inf, 3), 0.01), rep(0, 3))
  expect_identical(znorm(c(-Inf, 2, 3, 4), 0.01), rep(0, 4))
  # sax_via_window imputes NaN and NA (see test_interpolate_nan.R) and rejects Inf (see
  # test_finite.R); until then the windows holding Inf got the middle letters
  x <- c(sin(1:20), NaN, sin(1:20), Inf, sin(1:20))
  expect_error(sax_via_window(x, 5, 5, 3, "none", 0.01), "got Inf at index 42", fixed = TRUE)
  # a value whose square overflows gives a NaN SD, and its windows the middle letters
  x[42] <- 1.7e308
  sax <- sax_via_window(x, 5, 5, 3, "none", 0.01)
  expect_true(all(unlist(sax[as.character(37:41)]) == "bbbbb"))
  expect_false(any(unlist(sax[as.character(0:36)]) == "bbbbb"))
})

test_that("large constants have a standard deviation of 0", {
  # The uncorrected formula gives 0.0176 for 100 copies of 1e13 + 0.1, above the threshold,
  # and z-normalizes the window to all -1.
  x <- rep(1e13 + 0.1, 100)
  expect_identical(znorm(x, 0.01), rep(0, 100))
  # SD is exactly 0, so even the smallest positive threshold gives zeros
  expect_identical(znorm(x, .Machine$double.xmin), rep(0, 100))
  expect_identical(znorm(rep(1e12 + 0.1, 100), .Machine$double.xmin), rep(0, 100))
})

test_that("SAX words equal jmotif-sax's on flat and near-flat windows", {
  # Words from jmotif-sax e66ecee (ConformanceRunner sax_via_window, NONE, threshold 0.01).
  # flat12 is the jmotif-conformance case sax_via_window_flat.
  flat12 <- c(rep(5, 6), seq(0, 0.005, by = 0.001))
  words <- function(x, w, p, a) {
    s <- sax_via_window(x, w, p, a, "none", 0.01)
    unname(unlist(s[order(as.integer(names(s)))]))
  }
  expect_equal(words(flat12, 6, 3, 4), c("ccc", "cca", "dda", "dba", "daa", "dbb", "ccc"))
  expect_equal(words(flat12, 6, 3, 3), c("bbb", "cca", "cca", "cba", "caa", "caa", "bbb"))
  big <- c(rep(1e13 + 0.1, 100), 1e13 + 0.1 + (1:20))
  expect_equal(words(big, 100, 4, 4)[1:8],
               c("cccc", "bbbc", "bbbc", "bbbc", "bbbc", "bbbc", "bbbc", "bbbd"))
  edge <- c(rep(c(-0.0101, 0.0101), 3), rep(c(-0.0099, 0.0099), 3))
  expect_equal(words(edge, 6, 3, 4), c("ccc", "bbc", "ccc", "bcb", "ccc", "ccc", "ccc"))
})

test_that("discord searches see flat windows as zeros", {
  # Two flat stretches of one window each, at levels 3 and -9, in a sine. After
  # z-normalization both are zeros, so each is the other's exact nearest neighbour.
  # Kept raw (1.3.3) they were far from everything and won.
  x <- sin(2 * pi * (1:400) / 25)
  x[101:120] <- 3
  x[301:320] <- -9
  bf <- find_discords_brute_force(x, 20, 1, 0.01)
  hs <- find_discords_hotsax(x, 20, 4, 4, 0.01, 1, seed = 1)
  expect_false(bf$position %in% c(100, 300))
  expect_false(hs$position %in% c(100, 300))
  expect_equal(hs$nn_distance, bf$nn_distance)
})

test_that("RRA z-normalizes flat, NaN and large-offset spans to zeros", {
  # find_discords_rra has its own span z-normalization (rra.cpp); these three series reach
  # its sub-threshold branch, its NaN branch, and its SD formula. 1.3.3 gives other
  # discords on the first and third and stops with "'idx' is out of range" on the second.
  rra_top3 <- function(x, w) find_discords_rra(x, w, 4, 4, "none", 0.01, 3, seed = 0)

  # random walk with flat stretches at 5 and -2 and a near-flat one (SD 0.004)
  set.seed(1)
  x <- cumsum(rnorm(600))
  x[101:160] <- 5
  x[351:400] <- -2
  x[451:490] <- 1 + rnorm(40) * 0.004
  d <- rra_top3(x, 40)
  expect_equal(d$start, c(253L, 136L, 61L))
  # the 17-digit literal is this build's value; another compiler may differ in the last bits
  expect_equal(d$nn_distance, c(0.15230985646975212, 0.14706381534445098, 0.14504542497747513),
               tolerance = 1e-9)

  # NaN are imputed first. The square of 1.7e308 overflows, so every span holding it has
  # a NaN SD and maps to zeros, which lie 1 / sqrt(31) from any z-normalized span of 31
  # points, so the three discords tie at that distance. (The test used Inf until an
  # infinite value became an error.) Several spans tie, up to the last bit, so which three
  # are reported depends on the search order and the arithmetic; the test checks only that
  # they are spans without the huge value, at that distance.
  set.seed(1)
  y <- cumsum(rnorm(300))
  y[c(50, 51, 200)] <- c(NaN, NaN, 1.7e308)
  d <- rra_top3(y, 30)
  # the search's sum of squares rounds differently from 1 / sqrt(31) computed directly
  expect_equal(d$nn_distance, rep(1 / sqrt(31), 3), tolerance = 1e-9)
  expect_true(all(mapply(function(s, e) all(abs(y[(s + 1):e]) < 1e300, na.rm = TRUE),
                         d$start, d$end)))

  # a stretch of 1e13 + 0.1 has SD 0 only with the corrected formula
  set.seed(1)
  z <- 1e13 + cumsum(rnorm(300))
  z[100:180] <- 1e13 + 0.1
  d <- rra_top3(z, 30)
  expect_equal(d$start, c(259L, 59L, 16L))
  # the 17-digit literal is this build's value; another compiler may differ in the last bits
  expect_equal(d$nn_distance, c(0.17960640276028914, 0.17960536621768397, 0.17960531482965811),
               tolerance = 1e-9)
})

test_that("RRA zeroes the spans below n_threshold, PAA-reduced ones included", {
  # at 0.5 some spans and some PAA reductions of longer spans fall below the threshold;
  # the exhaustive search of helper-rra-oracle.R maps them to zeros too
  set.seed(15)
  x <- cumsum(rnorm(200))
  ref <- rra_reference_k(x, 20, 4, 4, "none", 1, thr = 0.5)
  d <- find_discords_rra(x, 20, 4, 4, "none", 0.5, 1, seed = 0)
  expect_identical(ref$ties, 1L)
  expect_identical(d$start, 99L)
  expect_identical(d$end, 120L)
  expect_identical(d$start, as.integer(ref$start))
  expect_equal(d$nn_distance, ref$nn_distance, tolerance = 1e-9)
})
