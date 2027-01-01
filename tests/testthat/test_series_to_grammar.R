test_that("the series grammar keeps token intervals and gives their RRA spans", {
  set.seed(470)
  walk <- cumsum(rnorm(200))
  set.seed(10)
  gaps <- cumsum(rnorm(300)) / 10
  gaps[70:73] <- NA
  cases <- list(walk = list(x = walk, w = 20L, p = 4, a = 4, threshold = 0.01),
                gaps = list(x = gaps, w = 30L, p = 3, a = 5, threshold = 0.15),
                ecg = list(x = ecg0606, w = 100L, p = 4, a = 4, threshold = 0.01))
  infer <- list(repair = str_to_repair_grammar, sequitur = str_to_sequitur_grammar)
  fields <- c("span_starts", "span_ends")

  for (case in names(cases)) {
    z <- cases[[case]]
    for (nr in c("none", "exact", "mindist")) {
      sax <- sax_via_window(z$x, z$w, z$p, z$a, nr, z$threshold)
      pos <- as.integer(names(sax))
      words <- paste(unlist(sax)[order(pos)], collapse = " ")
      pos <- sort(pos)
      # A run's last window starts just before the next retained window.
      # The last run reaches the end of the series.
      ends <- c(pos[-1] - 1L + z$w, length(z$x))

      for (g in names(infer)) {
        info <- paste(case, nr, g)
        rules <- series_to_grammar(z$x, z$w, z$p, z$a, nr, z$threshold, g)
        ref <- infer[[g]](words)
        expect_identical(lapply(rules, function(r) r[!names(r) %in% fields]), ref, info = info)
        spans <- lapply(ref, function(r) {
          if (r$rule_name == "R0") return(list(span_starts = integer(), span_ends = integer()))
          list(span_starts = pos[r$rule_interval_starts + 1],
               span_ends = ends[r$rule_interval_ends + 1])
        })
        expect_identical(lapply(rules, "[", fields), spans, info = info)
      }
    }
  }
  # One window gives one word, so the grammar is R0 alone.
  expect_identical(lapply(series_to_grammar(ecg0606[1:100], 100, 4, 4, "none"), "[", fields),
                   list(list(span_starts = integer(0), span_ends = integer(0))))
})

test_that("series_to_grammar reports the bad argument that find_discords_rra checks first", {
  args <- list(series = ecg0606[1:200], w_size = 30, paa_size = 4, a_size = 4,
               nr_strategy = "exact", n_threshold = 0.01, grammar = "repair")
  bad <- list(
    window = list(list(w_size = 201, n_threshold = 0),
                  "'w_size' must be between 1 and the series length (200), got 201"),
    paa = list(list(paa_size = NA_integer_), "'paa_size' must not be NA"),
    alphabet = list(list(a_size = NA_integer_), "'a_size' must not be NA"),
    threshold = list(list(n_threshold = 0, nr_strategy = "EXACT"),
                     "'n_threshold' must be finite and > 0, got 0"),
    strategy = list(list(nr_strategy = "EXACT", series = rep(NA_real_, 200)),
                    '\'nr_strategy\' must be one of "none", "exact" or "mindist", got "EXACT"'),
    missing = list(list(series = rep(NA_real_, 200), grammar = "Sequitur"),
                   "'series' holds only NaN or NA, so there is no value to impute from"),
    grammar = list(list(grammar = "Sequitur"),
                   "'grammar' must be one of \"repair\" or \"sequitur\", got \"Sequitur\""),
    factor = list(
      list(grammar = factor("sequitur")),
      '\'grammar\' must be one of "repair" or "sequitur", got an object of type integer'))
  for (case in names(bad)) {
    input <- args
    input[names(bad[[case]][[1]])] <- bad[[case]][[1]]
    expect_error(do.call(series_to_grammar, input), bad[[case]][[2]], fixed = TRUE, info = case)
  }
})

# saxpy's test_ecg0606_cross_port_pins, in tests/test_series_to_grammar.py, pins the same values.
test_that("the most frequent ecg0606 rules keep their spans", {
  # which.max takes the lowest rule number in a tie (both mindist rows).
  pins <- c(
    "repair none 195 1 88 121-222,123-224,125-226 cbcb cbcb",
    "repair exact 67 1 25 75-181,132-234,223-329 bbcb bccb",
    "repair mindist 18 1 9 57-205,502-650,794-943 bbcb bdbb",
    "sequitur none 201 75 66 14-115,16-117,96-197 bcbc bcbc",
    "sequitur exact 63 46 23 75-181,132-234,223-329 bbcb bccb",
    "sequitur mindist 13 4 4 318-475,765-921,1052-1209 dabb cbbd bbcb"
  )
  for (pin in pins) {
    args <- strsplit(pin, " ")[[1]]
    g <- args[1]
    nr <- args[2]
    # repair is the default
    rules <- if (g == "repair") series_to_grammar(ecg0606, 100, 4, 4, nr) else
      series_to_grammar(ecg0606, 100, 4, 4, nr, grammar = g)
    counts <- vapply(rules, function(r) length(r$span_starts), integer(1))
    id <- which.max(counts)
    top <- rules[[id]]
    spans <- paste(top$span_starts[1:3], top$span_ends[1:3], sep = "-", collapse = ",")
    expect_identical(paste(g, nr, length(rules) - 1, id - 1, counts[id], spans,
                           trimws(top$expanded_rule_string)), pin, info = paste(g, nr))
  }
})
