bag1 <- data.frame(
  "words" = c("this", "is", "a", "sample"),
  "counts" = c(1, 1, 2, 1),
  stringsAsFactors = FALSE
)

bag2 <- data.frame(
  "words" = c("this", "is", "another", "example"),
  "counts" = c(1, 1, 2, 3),
  stringsAsFactors = FALSE
)

ll <- list("1" = bag1, "2" = bag2)

tfidf <- bags_to_tfidf(ll)

test_that("test tfidf #1", {

  example <- log(1 + 3) * log(2 / 1)
  expect_equal(example, tfidf[tfidf$words == "example", 3])

  a <- log(1 + 2) * log(2 / 1)
  expect_equal(a, tfidf[tfidf$words == "a", 2])

})

test_that("bags_to_tfidf preserves class names", {
  expect_identical(names(tfidf), c("words", names(ll)))
})

test_that("bags_to_tfidf computes three-bag IDF denominator", {
  tf3 <- bags_to_tfidf(list(
    c1 = data.frame(words = c("aaa", "aab"), counts = c(1L, 1L), stringsAsFactors = FALSE),
    c2 = data.frame(words = c("aaa", "aac"), counts = c(1L, 1L), stringsAsFactors = FALSE),
    c3 = data.frame(words = "aad", counts = 1L, stringsAsFactors = FALSE)
  ))
  expect_equal(tf3$c1[tf3$words == "aaa"], log(2) * log(3 / 2))
})
