# Table-driven tests for classify_manyseries(), plus the CBF cross-port pin.

data("CBF", package = "jmotif")

loop_classify <- function(data, tfidf, w_size, paa_size, a_size, nr_strategy, n_threshold) {
  n <- nrow(data)
  out <- rep(NA_character_, n)
  for (i in seq_len(n)) {
    bag <- series_to_wordbag(data[i, ], w_size, paa_size, a_size, nr_strategy, n_threshold)
    cs <- cosine_sim(list(bag = bag, tfidf = tfidf))
    v <- cs$cosines
    if (any(v != v[1L])) {
      out[i] <- cs$classes[which.max(v)]
    }
  }
  out
}

cbf_tfidf <- function(nr_strategy, w = 60L, p = 6L, a = 6L, thr = 0.01) {
  train <- CBF[["data_train"]]
  labels <- CBF[["labels_train"]]
  classes <- sort(unique(labels))
  bags <- setNames(
    lapply(classes, function(cl) {
      manyseries_to_wordbag(train[labels == cl, , drop = FALSE], w, p, a, nr_strategy, thr)
    }),
    as.character(classes)
  )
  bags_to_tfidf(bags)
}

test_that("classify_manyseries matches the R loop across CBF, ties, gaps and empty input", {
  s_up <- c(1, 2, 3, 4, 5, 6)
  s_down <- c(6, 5, 4, 3, 2, 1)
  s_flat <- c(1, 1, 1, 1, 1, 1)
  s_up_gap <- c(10, 11, NA, NaN, 14, 15)
  x_thr <- (1:100) / 1000
  empty_bag <- data.frame(words = character(0), counts = integer(0), stringsAsFactors = FALSE)
  thr_tf <- bags_to_tfidf(list(
    A = data.frame(words = "bbb", counts = 1L, stringsAsFactors = FALSE),
    B = empty_bag
  ))
  sum_x <- rbind(c(1:98, 1, 1))
  sum_tf <- bags_to_tfidf(list(
    A = data.frame(words = c("abc", "bba", "bbb"), counts = c(2L, 1L, 3L),
                   stringsAsFactors = FALSE),
    B = data.frame(words = c("abc", "bba", "bbb"), counts = c(3L, 1L, 2L),
                   stringsAsFactors = FALSE),
    C = empty_bag
  ))
  norm_tf <- bags_to_tfidf(list(
    A = data.frame(words = c("aaa", "aab", "abc"), counts = c(1L, 2L, 3L),
                   stringsAsFactors = FALSE),
    B = data.frame(words = c("aaa", "aab", "abc"), counts = c(2L, 1L, 3L),
                   stringsAsFactors = FALSE),
    C = data.frame(words = "ccc", counts = 1L, stringsAsFactors = FALSE)
  ))
  tie3_tf <- bags_to_tfidf(list(
    A = data.frame(words = "abc", counts = 1L, stringsAsFactors = FALSE),
    B = data.frame(words = "bba", counts = 1L, stringsAsFactors = FALSE),
    C = data.frame(words = "bbb", counts = 1L, stringsAsFactors = FALSE)
  ))
  cbf_exact <- cbf_tfidf("exact")

  ok_case <- function(name, data, tfidf, expected = NULL, w = 4L, p = 2L, a = 3L,
                      nr = "exact", thr = 0.01, use_default = FALSE) {
    list(name = name, data = data, tfidf = tfidf, expected = expected,
         w = w, p = p, a = a, nr = nr, thr = thr, use_default = use_default)
  }

  cases <- list(
    ok_case("cbf_exact_default_threshold", CBF[["data_test"]], cbf_exact,
            w = 60L, p = 6L, a = 6L, use_default = TRUE),
    ok_case("cbf_mindist", CBF[["data_test"]], cbf_tfidf("mindist"),
            w = 60L, p = 6L, a = 6L, nr = "mindist"),
    ok_case("cbf_none", CBF[["data_test"]], cbf_tfidf("none", w = 40L, p = 5L, a = 4L),
            w = 40L, p = 5L, a = 4L, nr = "none"),
    ok_case("default_threshold_distinguishes_0.01", rbind(x_thr), thr_tf, "A",
            w = 20L, p = 3L, a = 3L, use_default = TRUE),
    ok_case("non_default_threshold_reaches_scoring", rbind(x_thr), thr_tf, NA_character_,
            w = 20L, p = 3L, a = 3L, thr = 0.001),
    ok_case("summation_order_decides_label", sum_x, sum_tf, "B", w = 20L, p = 3L, a = 3L),
    ok_case("summation_order_reversed_rows", sum_x, sum_tf[3:1, , drop = FALSE], "A",
            w = 20L, p = 3L, a = 3L),
    ok_case("class_norm_summation_order", rbind(1:100), norm_tf, "A", w = 20L, p = 3L, a = 3L),
    ok_case("model_row_subset", sum_x, sum_tf[c(1L, 3L), , drop = FALSE], "A",
            w = 20L, p = 3L, a = 3L),
    ok_case("handmade_plain_list_and_gaps_within_a_row", rbind(s_up, s_down, s_up_gap),
            list(words = c("ac", "ca"), "class-2" = c(2, 0), "1" = c(0, 2)),
            c("class-2", "1", "class-2")),
    ok_case("no_word_in_model_and_all_way_tie", rbind(s_flat, s_up),
            list(words = c("ac", "ca"), one = c(1, 0), two = c(0, 1)),
            c(NA_character_, "one")),
    ok_case("three_way_nonzero_tie", sum_x, tie3_tf, NA_character_, w = 20L, p = 3L, a = 3L),
    ok_case("tie_two_of_three_first_column_order", rbind(s_up),
            list(words = c("ac", "ca"), c1 = c(0, 1), c2 = c(1, 0), c3 = c(1, 0)),
            "c2"),
    ok_case("tie_two_of_three_reversed_column_order", rbind(s_up),
            list(words = c("ac", "ca"), c1 = c(0, 1), c3 = c(1, 0), c2 = c(1, 0)),
            "c3"),
    ok_case("zero_row_matrix", matrix(numeric(0), nrow = 0L, ncol = 128L), cbf_exact,
            character(0), w = 60L, p = 6L, a = 6L)
  )

  cbf_pred <- NULL
  for (case in cases) {
    got <- if (case$use_default) {
      classify_manyseries(case$data, case$tfidf, case$w, case$p, case$a, case$nr)
    } else {
      classify_manyseries(case$data, case$tfidf, case$w, case$p, case$a, case$nr, case$thr)
    }
    ref <- loop_classify(case$data, case$tfidf, case$w, case$p, case$a, case$nr, case$thr)
    expect_identical(got, ref, info = case$name)
    if (!is.null(case$expected)) {
      expect_identical(got, case$expected, info = case$name)
    }
    if (case$name == "cbf_exact_default_threshold") cbf_pred <- got
  }

  # CBF cross-port pin against saxpy (PIN.txt).
  truth <- as.character(CBF[["labels_test"]])
  expect_identical(sum(!is.na(cbf_pred) & cbf_pred == truth), 900L)
  expect_identical(sum(is.na(cbf_pred)), 0L)
  expect_identical(
    paste(cbf_pred[1:30], collapse = ","),
    "2,2,1,2,2,3,1,3,2,3,2,1,3,2,2,3,3,2,2,1,2,2,2,1,2,3,3,3,1,3"
  )
})

test_that("single bad inputs give the expected messages, including with zero rows", {
  s_up <- c(1, 2, 3, 4, 5, 6)
  good_tf <- list(words = c("ac", "ca"), one = c(1, 0), two = c(0, 1))
  err_case <- function(name, expected, data = rbind(s_up), tfidf = good_tf,
                       w = 4L, p = 2L, a = 3L, nr = "exact", thr = 0.01, check_loop = TRUE) {
    list(name = name, expected = expected, data = data, tfidf = tfidf,
         w = w, p = p, a = a, nr = nr, thr = thr, check_loop = check_loop)
  }

  error_cases <- list(
    err_case("bad_model_word_na", word_error("the TF-IDF model", 2L),
             tfidf = list(words = c("ac", NA_character_), one = c(1, 0), two = c(0, 1))),
    err_case("bad_model_word_empty", word_error("the TF-IDF model", 2L),
             tfidf = list(words = c("ac", ""), one = c(1, 0), two = c(0, 1))),
    err_case("bad_model_word_non_ascii", word_error("the TF-IDF model", 2L),
             tfidf = list(words = c("ac", "\xe9"), one = c(1, 0), two = c(0, 1))),
    err_case("bad_model_column_length",
             'the TF-IDF column "two" must have the same length as words',
             tfidf = list(words = c("ac", "ca"), one = c(1, 0), two = 1)),
    err_case("bad_model_with_zero_rows",
             'the TF-IDF column "A" must have the same length as words',
             data = matrix(numeric(0), 0L, 100L),
             tfidf = list(words = "abc", A = numeric(0), B = 0),
             w = 20L, p = 3L, a = 3L, check_loop = FALSE),
    err_case("bad_w_size_zero", "'w_size' must be between 1 and the series length (6), got 0",
             w = 0L),
    err_case("bad_w_size_too_large",
             "'w_size' must be between 1 and the series length (6), got 7", w = 7L),
    err_case("bad_w_size_na", "'w_size' must not be NA", w = NA_integer_),
    err_case("bad_paa_size", "'paa_size' must be between 1 and 'w_size' (4), got 5", p = 5L),
    err_case("bad_a_size", "'a_size' must be between 2 and 20, got 1", a = 1L),
    err_case("bad_nr_strategy",
             '\'nr_strategy\' must be one of "none", "exact" or "mindist", got "bogus"',
             nr = "bogus"),
    err_case("bad_n_threshold", "'n_threshold' must be finite and > 0, got Inf", thr = Inf),
    err_case("non_finite_row2",
             "series must be finite, got -Inf at index 3 in row 2 of 'data'",
             data = rbind(s_up, c(6, 5, -Inf, 3, 2, 1)), check_loop = FALSE),
    err_case("all_na_row2",
             "row 2 of 'data' holds only NaN or NA, so there is no value to impute from",
             data = rbind(s_up, rep(NA_real_, 6)), check_loop = FALSE)
  )

  for (case in error_cases) {
    got <- tryCatch({
      classify_manyseries(case$data, case$tfidf, case$w, case$p, case$a, case$nr, case$thr)
      NULL
    }, error = conditionMessage)
    if (case$check_loop) {
      ref <- tryCatch({
        loop_classify(case$data, case$tfidf, case$w, case$p, case$a, case$nr, case$thr)
        NULL
      }, error = conditionMessage)
      expect_identical(got, ref, info = case$name)
    }
    expect_identical(got, case$expected, info = case$name)
  }
})
