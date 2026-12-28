data("CBF")
w <- 60; p <- 6; a <- 6

bag1 <- manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == 1,],
                              w, p, a, "exact", 0.01)
bag2 <- manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == 2,],
                              w, p, a, "exact", 0.01)
bag3 <- manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == 3,],
                              w, p, a, "exact", 0.01)

sample <- (CBF[["data_test"]][CBF[["labels_test"]] == 3,])[1,]

test_that("test cosine sim #1", {

  tfidf <- bags_to_tfidf( list("cylinder" = bag1, "bell" = bag2, "funnel" = bag3) )
  bag <- series_to_wordbag(sample, w, p, a, "exact", 0.01)
  cosines <- cosine_sim(list("bag" = bag, "tfidf" = tfidf))
  expect_equal(3, which(cosines$cosines == max(cosines$cosines)))

})

test_that("cosine_sim returns 0 for zero-norm bag", {

  tfidf <- data.frame(
    words = c("w1", "w2"),
    classA = c(0, 0),
    classB = c(1, 2),
    stringsAsFactors = FALSE,
    check.names = FALSE
  )
  bag <- data.frame(words = character(0), counts = integer(0), stringsAsFactors = FALSE)
  cosines <- cosine_sim(list(bag = bag, tfidf = tfidf))
  expect_false(any(is.na(cosines$cosines)))
  expect_equal(cosines$cosines, c(0, 0))

})

test_that("cosine_sim keeps class names and counts words outside the model", {
  train <- list("1" = data.frame(words = c("a", "b"), counts = c(3, 1)),
                "class-3" = data.frame(words = c("b", "c"), counts = c(1, 3)))
  model <- bags_to_tfidf(train)
  plain <- list(words = c("a", "c"), "1" = c(1, 0), "class-3" = c(0, 1))
  cases <- list(
    list(c(a = 2L, b = 1L), c(2, 0) / sqrt(5)),
    list(c(a = 2L, c = 1L), c(2, 1) / sqrt(5)),
    list(c(a = 2L, b = 3L), c(0.55470019622522915, 0)),
    list(c(a = 2L, x = 1L, y = 1L), c(0.81649658092772615, 0))
  )
  for (tf in list(model, plain)) {
    for (case in cases) {
      counts <- case[[1]]
      bag <- data.frame(words = names(counts), counts = unname(counts))
      result <- cosine_sim(list(bag = bag, tfidf = tf))
      expect_identical(result$classes, names(train))
      expect_equal(result$cosines, case[[2]])
      expect_identical(result$classes[which.max(result$cosines)], "1")
    }
  }
  bag <- data.frame(words = "c", counts = 2L)
  expect_identical(cosine_sim(list(bag = bag, tfidf = model))$cosines, c(0, 1))
  names(train)[2] <- "words"
  result <- cosine_sim(list(bag = bag, tfidf = bags_to_tfidf(train)))
  expect_identical(result$classes, names(train))
  expect_identical(result$cosines, c(0, 1))
})

test_that("cosine_sim sums the query norm in model row order", {
  tf <- data.frame(words = c("c", "b", "a"), x = c(1, 2, 3))
  bag <- data.frame(words = c("a", "b", "c"), counts = c(1947538863, 260506171, 598887316))
  expect_identical(cosine_sim(list(bag = bag, tfidf = tf))$cosines, 0.90588891399096561)
})

test_that("cosine_sim finds bag words after a model word out of byte order, and words above 0x7F", {
  tf <- data.frame(words = c("c", "b", "d"), x = c(1, 2, 3))
  bag <- data.frame(words = c("c", "d"), counts = c(1L, 1L))
  expect_identical(cosine_sim(list(bag = bag, tfidf = tf))$cosines, 0.7559289460184544)
  tf <- data.frame(words = "\u00e9", x = 1)
  bag <- data.frame(words = c("a", "\u00e9"), counts = c(1L, 1L))
  expect_identical(cosine_sim(list(bag = bag, tfidf = tf))$cosines, 0.70710678118654746)
})
