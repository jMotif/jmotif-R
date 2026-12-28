a = c(2, 1, 0, 2, 0, 1, 1, 1)
b <- c(2, 1, 1, 1, 1, 0, 1, 1)

test_that("cosine similarity test", {

  expect_equal(0.1784162, as.numeric(cosine_dist(rbind(a,b))), tolerance = 1e-6)

})

test_that("cosine_dist handles zero-norm rows", {

  m <- rbind(c(0, 0, 0), c(1, 1, 1))
  d <- as.numeric(cosine_dist(m))
  expect_false(any(is.na(d)))
  expect_equal(d, 1)

  m2 <- rbind(c(0, 0, 0), c(0, 0, 0))
  expect_equal(as.numeric(cosine_dist(m2)), 1)

})

test_that("cosine_dist handles overflow, subnormal products and underflow", {
  for (x in c(1e80, 1e-80, 1e-90)) {
    m <- rbind(c(x, 0), c(x, 0), c(0, x), c(0, 0))
    expect_equal(as.numeric(cosine_dist(m)), c(0, 1, 1, 1, 1, 1))
    expect_equal(as.numeric(cosine_dist(rbind(c(x, 0), c(3 * x, 4 * x)))), 0.4)
  }
  expect_equal(as.numeric(cosine_dist(rbind(c(1e80, 0), c(1, 0)))), 0)
})

test_that("cosine_dist keeps the rounding of ordinary pairs", {
  set.seed(81)
  for (scale in c(rep(1, 5), 1e-5)) {
    m <- matrix(rnorm(20), 4) * scale
    norms_sq <- rowSums(m ^ 2)
    denom <- sqrt(norms_sq %*% t(norms_sq))
    sim <- m %*% t(m) / denom
    sim[denom == 0] <- 0
    expect_identical(cosine_dist(m), stats::as.dist(1 - sim))
  }
})
