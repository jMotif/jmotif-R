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

test_that(
  "cosine_sim sums the query norm in model row order, then the other words in byte order", {
  tf <- data.frame(words = c("c", "b", "a"), x = c(1, 2, 3))
  bag <- data.frame(words = c("a", "b", "c"), counts = c(1947538863, 260506171, 598887316))
  expect_identical(cosine_sim(list(bag = bag, tfidf = tf))$cosines, 0.90588891399096561)
  # Above 2^53 the norm is summed in doubles: matched words in model row order, then the rest
  # in byte order. 23^2 beside m^2 rounds by that order. In turn: a01..a20 before z; z before
  # the words it starts; sums between 2^53 and 2^54 (the second just above 2^53).
  m <- 2147483647
  small_a <- sprintf("a%02d", 1:20)
  small_z <- sprintf("z%02d", 1:20)
  tf_asc <- data.frame(words = c("m", "o"), x = c(1, 0))
  expect_identical(
    cosine_sim(list(bag = data.frame(words = c("z", "m", small_a), counts = c(m, m, rep(23, 20))),
                    tfidf = tf_asc))$cosines,
    0.70710678118654713
  )
  expect_identical(
    cosine_sim(list(bag = data.frame(words = c("z", small_z, "m"), counts = c(m, rep(23, 20), m)),
                    tfidf = tf_asc))$cosines,
    0.70710678118654668
  )
  expect_identical(
    cosine_sim(list(bag = data.frame(words = c("a", "b"), counts = c(52944697, 100961973)),
                    tfidf = list(words = "a", x = 1)))$cosines,
    0.4644189309068561
  )
  expect_identical(
    cosine_sim(list(bag = data.frame(words = c("a", "b"), counts = c(94906267, 3)),
                    tfidf = list(words = "a", x = 1)))$cosines,
    0.99999999999999967
  )
})

test_that("cosine_sim finds bag words after a model word out of byte order, and words above 0x7F", {
  tf <- data.frame(words = c("c", "b", "d"), x = c(1, 2, 3))
  bag <- data.frame(words = c("c", "d"), counts = c(1L, 1L))
  expect_identical(cosine_sim(list(bag = bag, tfidf = tf))$cosines, 0.7559289460184544)
  tf <- data.frame(words = "\u00e9", x = 1)
  bag <- data.frame(words = c("a", "\u00e9"), counts = c(1L, 1L))
  expect_identical(cosine_sim(list(bag = bag, tfidf = tf))$cosines, 0.70710678118654746)
})

test_that("cosine_sim: NA against NaN, counts of 0, row.names, model words the bag lacks", {
  # Mixed NA_real_ and NaN weights return the latest of NA and NaN in row order.
  b1 <- data.frame(words = "a", counts = 1L)
  r1 <- cosine_sim(list(bag = b1, tfidf = list(words = c("a", "b"), v = c(NA_real_, NaN))))$cosines
  r2 <- cosine_sim(list(bag = b1, tfidf = list(words = c("a", "b"), v = c(NaN, NA_real_))))$cosines
  expect_true(is.nan(r1))
  expect_true(is.na(r2) && !is.nan(r2))
  # NA_character_ and "NA" in a bag merge under byte key "NA".
  tf_na <- data.frame(words = c("NA", "b"), x = c(1, 0))
  bag_na <- data.frame(words = c(NA_character_, "NA", "out"), counts = c(2L, 1L, 4L))
  expect_identical(cosine_sim(list(bag = bag_na, tfidf = tf_na))$cosines, 0.59999999999999998)
  # Logical counts (FALSE is 0).
  tf_ab <- data.frame(words = c("a", "b"), x = c(1, 0))
  bag_l <- data.frame(words = c("a", "b", "out"), counts = c(TRUE, FALSE, TRUE))
  expect_identical(cosine_sim(list(bag = bag_l, tfidf = tf_ab))$cosines, 0.70710678118654746)
  # row.names as data.frame() stores them: integer(0) for no class, c(NA, -n) for n.
  res_0 <- cosine_sim(list(bag = b1, tfidf = data.frame(words = c("a", "b"))))
  expect_identical(res_0, data.frame(classes = character(0), cosines = numeric(0)))
  expect_identical(.row_names_info(res_0, 0L), integer(0))
  res_2 <- cosine_sim(list(bag = b1, tfidf = list(words = "a", x = 1, y = 2)))
  expect_identical(.row_names_info(res_2, 0L), c(NA_integer_, -2L))
  # The table keeps empty slots: a model word outside a bag of 16 words ends its probe.
  expect_identical(
    cosine_sim(list(bag = data.frame(words = sprintf("w%02d", 1:16), counts = rep(1L, 16)),
                    tfidf = list(words = "outside", x = 1)))$cosines,
    0
  )
  # These two words share one 64-bit hash under hash_bytes on a little-endian machine; if the
  # hash changes, rebuild the pair or this row no longer tests the key comparison.
  expect_identical(
    cosine_sim(list(bag = data.frame(words = "aaaaaaaaaakkeekb", counts = 1L),
                    tfidf = list(words = "aaaaaaafaakMeekq", x = 1)))$cosines,
    0
  )
})

test_that("cosine_sim matches equal bytes across distinct CHARSXPs (pre-1.4.0 save format)", {
  skip_if(getRversion() >= "4.7.0", "R >= 4.7.0 does not read save formats from before R 1.4.0")
  p <- tempfile()
  on.exit(unlink(p), add = TRUE)
  # "a" in R's ASCII save format from before R 1.4.0 (magic 1976): one symbol, three nodes
  # (CHARSXP, STRSXP, tagged pairlist), root 40. R loads the CHARSXP as an object of its own.
  # decl is the length the file declares for the CHARSXP: with 3 the object is longer than
  # its text, and a word still ends at its first NUL.
  decl <- 3L
  writeLines(c("1976", "1 3 2", '0 10 "oldword"', "1 20 2 30 3 40",
               sprintf('1 9 0 0 -1 %d "a"', decl),
               '2 16 0 0 -1 1 20', '3 2 0 0 -1 30 -1 10', '40'), p)
  e <- new.env(parent = emptyenv())
  suppressWarnings(load(p, envir = e))
  oldword <- get("oldword", envir = e)
  expect_identical(
    cosine_sim(list(bag = data.frame(words = "a", counts = 1L),
                    tfidf = list(words = oldword, x = 1)))$cosines,
    1
  )
  expect_identical(
    cosine_sim(list(bag = data.frame(words = oldword, counts = 1L),
                    tfidf = list(words = "a", x = 1)))$cosines,
    1
  )
  expect_identical(
    cosine_sim(list(bag = data.frame(words = c(oldword, "a"), counts = c(1L, 1L)),
                    tfidf = list(words = "a", x = 1)))$cosines,
    1
  )
})
