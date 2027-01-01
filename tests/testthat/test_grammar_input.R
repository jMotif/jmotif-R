test_that("both grammars reject missing input and tokens reserved for rules", {
  cases <- c("a b a b R1 R1" = 'token "R1" at position 4 contains R',
             "aR$ a" = 'token "aR$" at position 0 contains R',
             "a R" = 'token "R" at position 1 contains R',
             "a b $" = 'token "$" at position 2 contains $ or \\',
             "a a $b" = 'token "$b" at position 2 contains $ or \\',
             "a\\b c" = 'token "a\\b" at position 0 contains $ or \\',
             "100000" = 'token "100000" at position 0 is an integer of 100000 or more',
             "+0100000 a" = 'token "+0100000" at position 0 is an integer of 100000 or more',
             "R1 a a R1 a a R1" = 'token "R1" at position 0 contains R')
  for (infer in list(str_to_sequitur_grammar, str_to_repair_grammar)) {
    expect_error(infer(NA_character_), "'str' must not be NA", fixed = TRUE)
    expect_error(infer("NA 099999 abcder -100000 000000"), NA)
    expect_identical(infer("NA"), list(list(rule_name = "R0", rule_string = "NA",
                                            expanded_rule_string = "NA ",
                                            rule_interval_starts = -1, rule_interval_ends = 0)))
    for (s in names(cases)) {
      msg <- paste0("'str' ", cases[[s]], ": jmotif-gi reserves such tokens for rule names")
      expect_identical(tryCatch(infer(s), error = conditionMessage), msg)
    }
  }
})
