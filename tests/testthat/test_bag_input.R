test_that("training and query bags require matching columns and valid totals", {
  other <- data.frame(words = "c", counts = 1L)
  model <- data.frame(words = c("a", "c"), one = c(1, 0), two = c(0, 1))
  frame <- function(w, n) structure(list(words = w, counts = n), class = "data.frame",
                                    row.names = 1L)
  train <- function(b) bags_to_tfidf(list(one = b, two = other))
  query <- function(b) cosine_sim(list(bag = b, tfidf = model))
  # test_argument_checks.R already covers missing, infinite, negative and fractional
  # training counts.
  for (n in list(NA_integer_, NA_real_, NaN, Inf, -Inf, 1.7, -5)) {
    expect_error(query(frame("a", n)),
                 "the counts in 'bag' must be whole numbers >= 0, got ", fixed = TRUE)
  }
  for (n in list(NaN, -Inf)) {
    expect_error(train(frame("a", n)),
                 'the counts in bag "one" must be whole numbers >= 0, got ', fixed = TRUE)
  }
  expect_error(train(data.frame(words = c("a", ""), counts = c(-1, 1))), "the word in row 2",
               fixed = TRUE)
  for (use in list(train, query)) {
    where <- if (identical(use, train)) 'bag "one"' else "'bag'"
    for (b in list(frame(c("a", "b"), 1), frame("a", 1:2),
                   list(words = c("a", "b"), counts = 1),
                   list(counts = 1, words = c("a", "b")))) {
      msg <- sprintf('the words and counts in %s must have the same length', where)
      expect_error(use(b), msg, fixed = TRUE)
    }
    bag <- data.frame(words = c("a", "c"), counts = c(8, 1))
    expect_identical(use(list(counts = c(8, 1), words = c("a", "c"))), use(bag))
    bag$counts <- factor(c("8", "1"))
    for (b in list(bag, as.list(bag))) {
      expect_error(use(b), sprintf("the counts in %s must not be a factor", where), fixed = TRUE)
    }
    dup <- function(n) data.frame(words = c("a", "a", "c"), counts = c(n, 1, 1))
    msg <- sprintf('the total for word "a" in %s must be at most 2147483647', where)
    expect_error(use(dup(.Machine$integer.max)), msg, fixed = TRUE)
    msg <- sprintf('the total for word "ab" in %s must be at most 2147483647', where)
    expect_error(use(frame("ab", 2^31)), msg, fixed = TRUE)
    for (n in c(10, .Machine$integer.max - 1)) {
      expect_identical(use(dup(n)), use(data.frame(words = c("a", "c"), counts = c(n + 1, 1))))
    }
    expect_error(use(data.frame(words = factor("a"), counts = 1)),
                 "Expecting a string vector: [type=integer; required=STRSXP].", fixed = TRUE)
    expect_error(use(frame(1:2, c(1, 1))),
                 "Expecting a string vector: [type=integer; required=STRSXP].", fixed = TRUE)
  }
  for (n in list(1, 1:3)) {
    bad <- structure(list(words = c("a", "c"), one = n), class = "data.frame", row.names = 1L)
    expect_error(cosine_sim(list(bag = other, tfidf = bad)), 'column "one"', fixed = TRUE)
  }
  short <- structure(list(words = c("a", "c"), one = c(1, 0), two = 1),
                     class = "data.frame", row.names = 1:2)
  bag_a <- data.frame(words = "a", counts = 1, stringsAsFactors = FALSE)
  cases <- list(
    list(short, 'the TF-IDF column "two" must have the same length as words', other),
    list(list(words = c("a", "b", "c"), k = 1),
         'the TF-IDF column "k" must have the same length as words', other),
    list(data.frame(words = factor("a"), x = 1),
         "Expecting a string vector: [type=integer; required=STRSXP].", bag_a),
    list(data.frame(words = 1:2, x = c(1, 2)),
         "Expecting a string vector: [type=integer; required=STRSXP].",
         data.frame(words = "1", counts = 1, stringsAsFactors = FALSE)),
    list(data.frame(words = c(TRUE, FALSE), x = c(1, 2)),
         "Expecting a string vector: [type=logical; required=STRSXP].",
         data.frame(words = "TRUE", counts = 1, stringsAsFactors = FALSE)),
    list(list(words = c("\xe9", "a"), x = 1:2), word_error("the TF-IDF model", 1L), bag_a)
  )
  for (case in cases) {
    msg <- tryCatch({
      cosine_sim(list(bag = case[[3]], tfidf = case[[1]]))
      NULL
    }, error = conditionMessage)
    expect_identical(msg, case[[2]])
  }
})
