test_that("window and chunking checks use the full series length", {
  skip_if(.Machine$sizeof.pointer < 8)
  for (method in c("window", "sax", "chunking")) {
    check <- function(n) jmotif:::.series_length_probe(seq_len(n), method)
    expect_silent(check(.Machine$integer.max))
    for (n in c(2^31, 2^32, 2^32 + 10)) {
      msg <- paste0("series length must be at most 2147483647, got ", sprintf("%.0f", n))
      expect_identical(tryCatch(check(n), error = conditionMessage), msg)
    }
  }
})
