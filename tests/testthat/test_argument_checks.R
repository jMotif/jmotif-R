# Argument errors name the argument and the value, as the sliding-window functions do.

set.seed(1)
rw <- cumsum(rnorm(300))

test_that("sax_by_chunking() names paa_size and a_size", {
  # gave "'paa_num' must be at least 1", "'paa_num' size is invalid" and "'a_size' is invalid"
  expect_error(sax_by_chunking(rw, 0, 4, 0.01),
               "'paa_size' must be between 1 and the series length (300), got 0", fixed = TRUE)
  expect_error(sax_by_chunking(rw, 301, 4, 0.01),
               "'paa_size' must be between 1 and the series length (300), got 301", fixed = TRUE)
  expect_error(sax_by_chunking(rw, 10, 21, 0.01), "'a_size' must be between 2 and 20, got 21",
               fixed = TRUE)
  expect_error(sax_by_chunking(rw, NA, 4, 0.01), "'paa_size' must not be NA", fixed = TRUE)
  expect_length(sax_by_chunking(rw, 300, 4, 0.01), 300L)
  expect_error(alphabet_to_cuts(1), "'a_size' must be between 2 and 20, got 1", fixed = TRUE)
  expect_error(series_to_string(c(0, 1), 21), "'a_size' must be between 2 and 20, got 21",
               fixed = TRUE)
})

test_that("bags_to_tfidf() rejects two bags with one name and counts that are not whole", {
  b1 <- data.frame(words = c("aa", "bb"), counts = c(2, 1), stringsAsFactors = FALSE)
  b2 <- data.frame(words = c("aa", "cc"), counts = c(1, 3), stringsAsFactors = FALSE)
  # the second bag named "a" was read as the first, and the table came back empty
  expect_error(bags_to_tfidf(list(a = b1, a = b2)),
               "'data' holds two bags named \"a\"; bag names must differ", fixed = TRUE)
  # 1.9 counted as 1
  b3 <- b2
  b3$counts <- c(1.9, 3)
  expect_error(bags_to_tfidf(list(a = b1, b = b3)),
               "the counts in bag \"b\" must be whole numbers >= 0, got 1.9", fixed = TRUE)
  b3$counts <- c(NA, 3)
  expect_error(bags_to_tfidf(list(a = b1, b = b3)), "must be whole numbers >= 0, got NA",
               fixed = TRUE)
  b3$counts <- c(Inf, 3)
  expect_error(bags_to_tfidf(list(a = b1, b = b3)), "must be whole numbers >= 0, got Inf",
               fixed = TRUE)
  # whole numbers stored as doubles or integers give the same table
  b4 <- b2
  b4$counts <- as.integer(b4$counts)
  expect_identical(bags_to_tfidf(list(a = b1, b = b2)), bags_to_tfidf(list(a = b1, b = b4)))
})

test_that("bags_to_tfidf() rejects a negative count", {
  b1 <- data.frame(words = c("aa", "bb"), counts = c(2, 1), stringsAsFactors = FALSE)
  b2 <- data.frame(words = c("aa", "cc"), counts = c(-1, 3), stringsAsFactors = FALSE)
  expect_error(bags_to_tfidf(list(a = b1, b = b2)),
               "the counts in bag \"b\" must be whole numbers >= 0, got -1", fixed = TRUE)
  b2$counts <- c(0, 3)
  expect_silent(bags_to_tfidf(list(a = b1, b = b2)))
})

test_that("early_abandoned_dist() rejects a negative limit", {
  # -2 was squared and worked as 2: the call below returned 1.414214
  expect_error(early_abandoned_dist(c(0, 0), c(1, 1), -2), "'upper_limit' must be >= 0, got -2",
               fixed = TRUE)
  expect_error(early_abandoned_dist(c(0, 0), c(1, 1), NaN), "'upper_limit' must be >= 0, got NaN",
               fixed = TRUE)
  # %g printed -Inf as "-inf"
  expect_error(early_abandoned_dist(c(0, 0), c(1, 1), -Inf),
               "'upper_limit' must be >= 0, got -Inf", fixed = TRUE)
  expect_equal(early_abandoned_dist(c(0, 0), c(1, 1), Inf), sqrt(2))
  expect_equal(early_abandoned_dist(c(0, 0), c(0, 0), 0), 0)
})

test_that("subseries() says which bounds are wrong", {
  # start after end stopped with R's "negative length vectors are not allowed"
  x <- 1:10 + 0.5
  expect_error(subseries(x, 5, 2),
               "'start' and 'end' must satisfy 0 <= start <= end <= length(ts) (10), got start 5, end 2",
               fixed = TRUE)
  expect_error(subseries(x, -1, 2), "got start -1, end 2", fixed = TRUE)
  expect_identical(subseries(x, 2, 2), numeric(0))
  # an NA bound arrived as -2147483648 and was reported as that number
  expect_error(subseries(x, NA, 2), "'start' must not be NA", fixed = TRUE)
  expect_error(subseries(x, 0, NA), "'end' must not be NA", fixed = TRUE)
})
