test_that("both grammars require single spaces between tokens", {
  latin1 <- "caf\xe9  b"
  Encoding(latin1) <- "latin1"
  bad <- list(list(" a", 0), list("a ", 1), list("a  b", 2), list("a   b", 2),
              list(" ", 0), list("   ", 0), list("a a  $b", 4), list("R1  a", 3),
              list("\u00e9  b", 3), list(latin1, 5), list("a\xff  b", 3))
  empty <- list(list(rule_name = "R0", rule_string = "", expanded_rule_string = " ",
                     rule_interval_starts = -1, rule_interval_ends = 0))
  for (infer in list(str_to_repair_grammar, str_to_sequitur_grammar)) {
    for (row in bad) {
      msg <- paste("'str' has an unexpected space at byte position", row[[2]])
      expect_identical(tryCatch(infer(row[[1]]), error = conditionMessage), msg)
    }
    expect_identical(infer(""), empty)
    for (s in c("a", "a b a b", "a\tb c\nd", "\ta", "a\t", "\na", "a\n",
                "a\t\tb", "a\n\tb", "a\t b")) {
      expect_identical(infer(s)[[1]]$expanded_rule_string, paste0(s, " "))
    }
  }
})
