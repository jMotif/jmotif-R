m3 <- sax_distance_matrix(3)

test_that("testing Distance Matrix", {
  expect_equal(m3[1, 1], 0)
  expect_equal(m3[1, 3], 0.7421040279 )
  expect_error(sax_distance_matrix(0))
  expect_error(sax_distance_matrix(21))
})

str1 <- c('a', 'b', 'c')
str2 <- c('c', 'b', 'a')
str3 <- c('a', 'b', 'b')

test_that("testing min_dist", {

  # dist(a, c) at alphabet 3 is beta_2 - beta_1 = 0.8614546; Java's saxMinDist agrees
  expect_equal(min_dist(str1, str2, 3), sqrt(2) * 0.8614546)

  expect_equal(min_dist(str2, str3, 3), 0.8614546)

  # one-letter strings: indexing must not go through diag() of a scalar
  expect_equal(min_dist("a", "c", 3), 0.8614546)
  # the literal is rounded to 8 significant digits
  expect_equal(min_dist("a", "j", 10), 2.5631031, tolerance = 1e-7)

  expect_equal(min_dist(str2, str3, 3, compression_ratio = 4), 2 * 0.8614546)

  expect_equal(min_dist(str1, str3, 3), 0)

  expect_error(min_dist(str1, str3, 2))

  expect_error(min_dist(str1, str3[1:2], 2))

  expect_error(min_dist("A", "a", 26))
})

test_that("a single string is split into its letters", {
  # letters_to_idx() reads the first letter of each element, so min_dist("abc", "cba", 3)
  # compared a with c only and returned 0.8614546
  expect_equal(min_dist("abc", "cba", 3), min_dist(str1, str2, 3))
  # the literal is rounded to 8 significant digits
  expect_equal(min_dist("abc", "cba", 3), 1.2182808, tolerance = 1e-7)
  expect_equal(min_dist("abc", str3, 3), 0)
  expect_error(min_dist("abc", "ab", 3), "equal length")
})

test_that("min_dist checks the range of both words, the first before converting the second", {
  msg <- "error: some symbol(s) in the string(s) exceed(s) the alphabet size!"
  expect_error(min_dist("abd", "abC", 3), msg, fixed = TRUE)
  expect_error(min_dist("abc", "abd", 3), msg, fixed = TRUE)
})
