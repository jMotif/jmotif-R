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
  for (use in list(train, query)) {
    where <- if (identical(use, train)) 'bag "one"' else "'bag'"
    for (b in list(frame(c("a", "b"), 1), frame("a", 1:2))) {
      msg <- sprintf('the words and counts in %s must have the same length', where)
      expect_error(use(b), msg, fixed = TRUE)
    }
    dup <- function(n) data.frame(words = c("a", "a", "c"), counts = c(n, 1, 1))
    msg <- sprintf('the total for word "a" in %s must be at most 2147483647', where)
    for (b in list(frame("a", 2^31), dup(.Machine$integer.max))) {
      expect_error(use(b), msg, fixed = TRUE)
    }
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
  w_raw <- rawToChar(as.raw(c(0x63, 0x61, 0x66, 0xc3, 0xa9)))
  w_utf8 <- w_raw
  Encoding(w_utf8) <- "UTF-8"
  w_bytes <- w_raw
  Encoding(w_bytes) <- "bytes"
  w_extra <- rawToChar(as.raw(c(0x78, 0xff)))
  Encoding(w_extra) <- "bytes"
  w_latin1 <- rawToChar(as.raw(c(0x63, 0x61, 0x66, 0xe9)))
  Encoding(w_latin1) <- "latin1"
  bag_na <- data.frame(words = "NA", counts = 1, stringsAsFactors = FALSE)
  bag_a <- data.frame(words = "a", counts = 1, stringsAsFactors = FALSE)
  bag_utf8 <- data.frame(words = w_utf8, counts = 1, stringsAsFactors = FALSE)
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
    list(data.frame(words = c(NA_character_, "NA"), x = c(1, 2), stringsAsFactors = FALSE),
         "the TF-IDF model holds a missing word in row 1; model words must be unique strings",
         bag_na),
    list(data.frame(words = c("NA", NA_character_), x = c(1, 2), stringsAsFactors = FALSE),
         "the TF-IDF model holds a missing word in row 2; model words must be unique strings",
         bag_na),
    list(data.frame(words = c("a", NA_character_), x = c(1, 2), stringsAsFactors = FALSE),
         "the TF-IDF model holds a missing word in row 2; model words must be unique strings",
         bag_a),
    list(list(words = c(w_utf8, w_bytes), x = c(1, 2)),
         "the TF-IDF model holds a word marked as bytes in row 2; model words must be unique strings",
         bag_utf8),
    list(list(words = w_bytes, x = 1),
         "the TF-IDF model holds a word marked as bytes in row 1; model words must be unique strings",
         other),
    list(list(words = c(w_bytes, "a", "a"), x = c(1, 2, 3)),
         "the TF-IDF model holds a word marked as bytes in row 1; model words must be unique strings",
         bag_a),
    list(list(words = c("a", w_bytes), x = c(1, 2)),
         "the TF-IDF model holds a word marked as bytes in row 2; model words must be unique strings",
         data.frame(words = character(0), counts = numeric(0), stringsAsFactors = FALSE)),
    list(list(words = c("a", "b", w_bytes), x = c(1, 2, 3)),
         "the TF-IDF model holds a word marked as bytes in row 3; model words must be unique strings",
         bag_a),
    list(list(words = c(w_bytes, NA_character_), x = c(1, 2)),
         "the TF-IDF model holds a word marked as bytes in row 1; model words must be unique strings",
         bag_na),
    list(list(words = c(NA_character_, w_bytes), x = c(1, 2)),
         "the TF-IDF model holds a missing word in row 1; model words must be unique strings",
         bag_na),
    # With a bytes word in the model, R's duplicate search finds the word repeated in rows 2
    # and 3 in some processes only.
    list(data.frame(words = c(w_extra, w_utf8, w_latin1, "a", "b", "c", "d", "e"),
                    c1 = as.numeric(1:8), c2 = as.numeric(8:1), stringsAsFactors = FALSE),
         "the TF-IDF model holds a word marked as bytes in row 1; model words must be unique strings",
         data.frame(words = c("a", "q"), counts = 1:2, stringsAsFactors = FALSE)),
    list(list(words = c(w_utf8, w_raw), x = c(1, 2)),
         paste0('the TF-IDF model holds word "', w_raw, '" in rows 1 and 2; model words must be unique'),
         bag_utf8),
    list(data.frame(words = c("a", "a"), x = c(1, 2), stringsAsFactors = FALSE),
         'the TF-IDF model holds word "a" in rows 1 and 2; model words must be unique', other),
    list(data.frame(words = c("b", "a", "c", "a"), x = c(1, 2, 3, 4), stringsAsFactors = FALSE),
         'the TF-IDF model holds word "a" in rows 2 and 4; model words must be unique', other),
    list(list(words = c("b", w_utf8, w_latin1), x = c(1, 2, 3)),
         paste0('the TF-IDF model holds word "', w_raw, '" in rows 2 and 3; model words must be unique'),
         other)
  )
  for (case in cases) {
    msg <- tryCatch({
      cosine_sim(list(bag = case[[3]], tfidf = case[[1]]))
      NULL
    }, error = conditionMessage)
    expect_identical(msg, case[[2]])
  }
})
