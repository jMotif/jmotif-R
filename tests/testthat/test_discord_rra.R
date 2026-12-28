test_that("find discord with RRA", {
  # RRA z-normalizes subsequences before the distance (matching HOT-SAX and the
  # canonical jMotif GrammarViz RRA), so the top discord is the variable-length
  # region beginning at the ecg0606 anomaly near position 430 -- the same window
  # HOT-SAX reports -- rather than the raw-distance region near 363 of earlier
  # versions. Since RePair substitutes left to right the region starts at 431, as in
  # GrammarViz 3.0.7 (430 with the right-to-left substitution of 1.3.3).
  discords <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 4)
  expect_true(discords[1,]$start <= 431)
  expect_true(discords[1,]$end > 430)
})

# Spans as GrammarViz 3.0.7 (jmotif-conformance RRAConformanceRunner) reports them:
# 431-532 at w 100 and 430-551 at w 120. 1.3.3 gave 430-531 (nn 0.054235681140201275)
# and 430-551 (nn 0.04856148607272408).
expect_ecg_rra_top <- function(w, start, end, nn_distance) {
  discords <- find_discords_rra(ecg0606, w, 4, 4, "none", 0.01, 1, seed = 0L)
  expect_equal(discords[1, ]$start, start)
  expect_equal(discords[1, ]$end, end)
  # the literal is this build's value; another compiler may differ in the last bits
  expect_equal(discords[1, ]$nn_distance, nn_distance, tolerance = 1e-12)
}

test_that("RRA tier-B exact span w100 seed=0 (rra_ecg_top_region)", {
  expect_ecg_rra_top(100, 431L, 532L, 0.052737154374302236)
})

test_that("RRA tier-B exact span w120 seed=0 (rra_ecg_top_region_w120)", {
  expect_ecg_rra_top(120, 430L, 551L, 0.047012244182358949)
})

test_that("RRA w150/p7/a4 does not emit a zero-gap top discord", {
  discords <- find_discords_rra(ecg0606, 150, 7, 4, "none", 0.01, 1, seed = 0L)
  # 1006 in 1.3.3; GrammarViz 3.0.7 gives 1008-1175
  expect_equal(discords[1, ]$start, 1010L)
  expect_equal(discords[1, ]$end, 1175L)
  expect_false(discords[1, ]$rule_id == -1L && discords[1, ]$length == 1L)
  expect_true(discords[1, ]$length >= 7L)
  expect_true(discords[1, ]$nn_distance > 0)
})

test_that("RRA span-cache budget does not change the results", {
  # off, a budget that fills mid-search, a small one, and no cap
  ref <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 3, seed = 0L)
  for (b in c(0, 0.05, 1, Inf)) {
    got <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 3, seed = 0L,
                             span_cache_mb = b)
    expect_identical(got, ref)
  }
})

test_that("RRA rejects negative and missing span-cache budgets", {
  for (b in c(-1, NaN, NA_real_)) {
    expect_error(find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 1,
                                   span_cache_mb = b),
                 "'span_cache_mb' must be >= 0", fixed = TRUE)
  }
})

test_that("RRA span-cache budget does not change the results on flat stretches", {
  # the series of "RRA z-normalizes flat, NaN and large-offset spans to zeros"; with no
  # budget every span is computed on each call, below the threshold as zeros too
  set.seed(1)
  x <- cumsum(rnorm(600))
  x[101:160] <- 5
  x[351:400] <- -2
  x[451:490] <- 1 + rnorm(40) * 0.004
  ref <- find_discords_rra(x, 40, 4, 4, "none", 0.01, 3, seed = 0L)
  expect_identical(find_discords_rra(x, 40, 4, 4, "none", 0.01, 3, seed = 0L,
                                     span_cache_mb = 0), ref)
})
