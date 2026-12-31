test_that("check_tfidf returns a sound model invisibly", {
  model <- bags_to_tfidf(list(one = data.frame(words = c("a", "b"), counts = 1:2),
                              two = data.frame(words = c("a", "c"), counts = 3:4)))
  expect_invisible(check_tfidf(model))
  expect_identical(check_tfidf(model), model)
  # Against a fresh literal: a comparison with the argument passes for a check that changed it.
  literal <- function() list(words = c("ab", "a", "b"), x = c(1, 2, 3))
  plain <- literal()
  expect_identical(check_tfidf(plain), literal())
  expect_identical(plain, literal())
})

test_that("check_tfidf stops on non-character, missing, empty, non-ASCII or repeated words", {
  repeated <- function(word, first, second) {
    paste0('the TF-IDF model holds word "', word, '" in rows ', first, " and ", second,
           "; model words must be unique")
  }
  cases <- c(
    lapply(bad_words(), function(word) list(c("a", word), word_error("the TF-IDF model"))),
    list(
      list(c("b", "a", "c", "a", "c"), repeated("a", 2, 4)),
      # The first bad row is reported.
      list(c("ab", "ab", NA), repeated("ab", 1, 2)),
      list(c("a", NA, "a"), word_error("the TF-IDF model")),
      list(factor("a"), "Expecting a string vector: [type=integer; required=STRSXP].")
    )
  )
  for (case in cases) {
    model <- list(words = case[[1]], x = seq_along(case[[1]]))
    expect_identical(tryCatch(check_tfidf(model), error = conditionMessage), case[[2]])
  }
})
