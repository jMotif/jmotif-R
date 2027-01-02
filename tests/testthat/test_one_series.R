test_that("a series is a vector or a one-column matrix, not a factor or a wider array", {
  x <- ecg0606[1:20]
  calls <- list(
    znorm = list(),
    paa = list(4),
    subseries = list(2, 8),
    interpolate_nan = list(),
    series_to_chars = list(4),
    series_to_string = list(4),
    sax_via_window = list(5, 3, 4, "none", 0.01),
    sax_by_chunking = list(4, 4, 0.01),
    series_to_wordbag = list(5, 3, 4, "none", 0.01),
    series_to_grammar = list(5, 3, 4, "none"),
    find_discords_brute_force = list(5, 1, seed = 42),
    find_discords_hotsax = list(5, 3, 4, 0.01, 1, 42),
    find_discords_rra = list(5, 3, 4, "none", 0.01, 1, 42)
  )
  msg <- function(call) tryCatch(call, error = conditionMessage)
  for (name in names(calls)) {
    arg <- if (name %in% c("series_to_grammar", "find_discords_rra")) "'series'" else "'ts'"
    run <- function(y) do.call(name, c(list(y), calls[[name]]))
    expect_identical(msg(run(factor(x))), paste(arg, "must be a numeric vector, not a factor"),
                     info = name)
    expect_identical(msg(run(matrix(x, ncol = 2))),
                     paste(arg, "must be one series, not a matrix with 2 columns"), info = name)
    expect_identical(msg(run(matrix(x, nrow = 1))),
                     paste(arg, "must be one series, not a matrix with 20 columns"), info = name)
    expect_identical(msg(run(array(x, c(10, 1, 2)))),
                     paste(arg, "must be one series, not an array with 3 dimensions"), info = name)
    plain <- run(x)
    expect_identical(run(matrix(x, ncol = 1)), plain, info = name)
    expect_identical(run(ts(x)), plain, info = name)
    expect_identical(run(array(x)), plain, info = name)
  }
})
