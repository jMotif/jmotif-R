# The numerosity reduction strategy is "none", "exact" or "mindist". Any other value used
# to mean "none" without a warning: sax_via_window(x, 30, 4, 4, "EXACT", 0.01) on the walk
# below gave 271 words, where "exact" gives fewer.

set.seed(42)
x <- cumsum(rnorm(300))
m <- rbind(x, rev(x))
msg <- function(got) {
  paste0("'nr_strategy' must be one of \"none\", \"exact\" or \"mindist\", got ", got)
}

test_that("an unknown strategy is an error that lists the accepted values", {
  for (nr in c("EXACT", "None", "exact ", "", "repeat")) {
    got <- paste0("\"", nr, "\"")
    expect_error(sax_via_window(x, 30, 4, 4, nr, 0.01), msg(got), fixed = TRUE)
    expect_error(series_to_wordbag(x, 30, 4, 4, nr, 0.01), msg(got), fixed = TRUE)
    expect_error(manyseries_to_wordbag(m, 30, 4, 4, nr, 0.01), msg(got), fixed = TRUE)
    expect_error(find_discords_rra(x, 30, 4, 4, nr, 0.01, 1), msg(got), fixed = TRUE)
  }
  expect_error(sax_via_window(x, 30, 4, 4, NA_character_, 0.01), msg("NA"), fixed = TRUE)
  expect_error(sax_via_window(x, 30, 4, 4, c("none", "exact"), 0.01),
               msg("a vector of length 2"), fixed = TRUE)
})

test_that("the three strategies still work", {
  expect_length(sax_via_window(x, 30, 4, 4, "none", 0.01), 271L)
  expect_lt(length(sax_via_window(x, 30, 4, 4, "exact", 0.01)), 271L)
  expect_lt(length(sax_via_window(x, 30, 4, 4, "mindist", 0.01)),
            length(sax_via_window(x, 30, 4, 4, "exact", 0.01)))
})
