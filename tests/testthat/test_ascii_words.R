test_that("cosine_sim requires non-missing, non-empty ASCII words in bag and model", {
  bag <- data.frame(words = c("a", "\x01\x7f"), counts = c(3L, 4L))
  model <- list(words = bag$words, x = c(0, 1))
  expect_identical(cosine_sim(list(bag = bag, tfidf = model))$cosines, 4 / 5)
  query <- function(b, tf) tryCatch(cosine_sim(list(bag = b, tfidf = tf)), error = conditionMessage)
  for (word in bad_words()) {
    bad <- bag
    bad$words[2] <- word
    tf <- model
    tf$words[2] <- word
    # When both are invalid the bag is checked first.
    expect_identical(query(bad, tf), word_error("'bag'"))
    expect_identical(query(bag, tf), word_error("the TF-IDF model"))
  }
  # The guard reads eight bytes at a time and the rest byte by byte; a high byte must count in
  # each place.
  for (n in 1:10) {
    for (word in paste0(strrep("a", 0:(n - 1)), "\x80", strrep("a", (n - 1):0))) {
      tf <- model
      tf$words[2] <- word
      expect_identical(query(bag, tf), word_error("the TF-IDF model"))
    }
  }
})

test_that("bags_to_tfidf requires non-missing, non-empty ASCII words in each bag", {
  long <- "\x01\x7fabcdefgh"
  one <- data.frame(words = "a", counts = 1L)
  two <- data.frame(words = c("a", long, "a"), counts = c(3L, 4L, 1L))
  expect_equal(bags_to_tfidf(list(one = one, two = two)),
               data.frame(words = long, one = 0, two = log(5) * log(2)))
  for (word in bad_words()) {
    for (row in 1:3) {
      bad <- two
      bad$words[row] <- word
      result <- tryCatch(bags_to_tfidf(list(one = one, two = bad)), error = conditionMessage)
      expect_identical(result, word_error('bag "two"', row))
    }
  }
})

test_that("a class label must be an ASCII string", {
  # The first label ends in an ASCII byte: the guard must keep an earlier high byte.
  latin1 <- "caf\xe9s"
  Encoding(latin1) <- "latin1"
  utf8 <- "caf\xc3\xa9"
  Encoding(utf8) <- "UTF-8"
  labels <- list(latin1, utf8, "\x80")
  bag <- data.frame(words = "a", counts = 1L)
  series <- matrix(sin(1:40), nrow = 1)
  msg <- function(call) tryCatch(call, error = conditionMessage)
  # Each label takes its own position among three classes.
  for (k in 1:3) {
    classes <- c("one", "two", "three")
    classes[k] <- labels[[k]]
    in_data <- paste("class label", k, "of 'data' must be an ASCII string")
    in_model <- paste("class label", k, "of the TF-IDF model must be an ASCII string")
    expect_identical(msg(bags_to_tfidf(setNames(list(bag, bag, bag), classes))), in_data)
    model <- setNames(data.frame("a", 1, 1, 1), c("words", classes))
    expect_identical(msg(cosine_sim(list(bag = bag, tfidf = model))), in_model)
    expect_identical(msg(classify_manyseries(series, model, 8, 4, 3, "none")), in_model)
  }
})
