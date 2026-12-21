# Sequitur grammars equal jmotif-gi's, and RRA on them gives GrammarViz's discords.
#
# The expected grammars are the output of jmotif-gi 0ecbc12, whose Sequitur is that of
# 2.2.0: SequiturFactory.runSequitur(str).toGrammarRulesData(). R0 is written as
# str_to_repair_grammar() writes it: from -1 to the last token, the input plus a space.
# The last row has only empty tokens, which jmotif-gi skips: it is the R0 that
# str_to_repair_grammar() gives.
# The expected discords are those of GrammarViz 2d00ae8 with jmotif-gi 2.2.0, seed 0:
# SequiturFactory.series2SequiturRules(), RRAIntervalBuilder.buildFromGrammarRules() and
# RRAImplementation.series2RRAAnomalies().

rule <- function(name, string, expanded, starts, ends) {
  list(rule_name = name, rule_string = string, expanded_rule_string = expanded,
       rule_interval_starts = starts, rule_interval_ends = ends)
}

# Each row fails for a wrong implementation that passes the rows above it.
grammars <- list(
  # rule utility, the reuse of a rule, the index around a new rule, the reference
  # counts, the rule numbers, the occurrences inside other rules
  list(str = "a b c d b c a b c d b c", rules = list(
    rule("R0", "R1 R1", "a b c d b c a b c d b c ", -1, 11),
    rule("R1", "a R2 d R2", "a b c d b c", c(0, 6), c(5, 11)),
    rule("R2", "b c", "b c", c(1, 4, 7, 10), c(2, 5, 8, 11)))),
  # rule utility after every match of an append; R3 is named once and stays, as in
  # jmotif-gi
  list(str = "a a b b b a a b a b b a a b", rules = list(
    rule("R0", "R1 R2 a R2", "a a b b b a a b a b b a a b ", -1, 13),
    rule("R1", "a a b", "a a b", c(0, 5, 11), c(2, 7, 13)),
    rule("R2", "b R3", "b b a a b", c(3, 9), c(7, 13)),
    rule("R3", "b R1", "b a a b", c(4, 10), c(7, 13)))),
  # two overlapping digrams make no rule; a digram leaves the index only with the symbol
  # that owns it (to its right); a rule named twice stays a rule
  list(str = "a a a a a a a a", rules = list(
    rule("R0", "R1 R1", "a a a a a a a a ", -1, 7),
    rule("R1", "R2 R2", "a a a a", c(0, 4), c(3, 7)),
    rule("R2", "a a", "a a", c(0, 2, 4, 6), c(1, 3, 5, 7)))),
  # jmotif-gi's grammar, not the reference implementation's: "b a" stays twice
  list(str = "a b a a b a b a", rules = list(
    rule("R0", "R1 R1 b a", "a b a a b a b a ", -1, 7),
    rule("R1", "a b a", "a b a", c(0, 3), c(2, 5)))),
  # rules are numbered breadth first; a replaced symbol's digram leaves the index
  list(str = "b b a b b a a a b a b b b", rules = list(
    rule("R0", "R1 R1 a R2 R2 R3", "b b a b b a a a b a b b b ", -1, 12),
    rule("R1", "R3 a", "b b a", c(0, 3), c(2, 5)),
    rule("R2", "a b", "a b", c(7, 9), c(8, 10)),
    rule("R3", "b b", "b b", c(0, 3, 11), c(1, 4, 12)))),
  # the owner of a digram, for the symbol before the earlier digram
  list(str = "c c c a c a b b c c", rules = list(
    rule("R0", "R1 R2 R2 b b R1", "c c c a c a b b c c ", -1, 9),
    rule("R1", "c c", "c c", c(0, 8), c(1, 9)),
    rule("R2", "c a", "c a", c(2, 4), c(3, 5)))),
  # the owner of a digram, for the symbol before the digram at the end of R0
  list(str = "a b a a a b b b a a a", rules = list(
    rule("R0", "R1 R2 R1 b b R2 a", "a b a a a b b b a a a ", -1, 10),
    rule("R1", "a b", "a b", c(0, 4), c(1, 5)),
    rule("R2", "a a", "a a", c(2, 8), c(3, 9)))),
  # one space is two empty tokens, as in str_to_repair_grammar()
  list(str = " ", rules = list(
    rule("R0", " ", "  ", -1, 1)))
)

test_that("str_to_sequitur_grammar() gives the grammars of jmotif-gi", {
  for (row in grammars) {
    expect_identical(str_to_sequitur_grammar(row$str), row$rules, info = row$str)
  }
})

test_that("str_to_repair_grammar() returns the list it returned before", {
  # _rules_to_list() also builds str_to_repair_grammar()'s list; expected: the output of d6d02db
  expect_identical(str_to_repair_grammar("a b a b"), list(
    rule("R0", "R1 R1", "a b a b ", -1, 3),
    rule("R1", "a b", "a b", c(0, 2), c(1, 3))))
})

test_that("RRA on a Sequitur grammar gives the discords of GrammarViz", {
  # jmotif-conformance datasets/rw300_seed152.csv
  rw300 <- as.numeric(readLines(test_path("fixtures", "rw300_seed152.csv")))
  rows <- list(
    # RePair gives 383-494 first; rule 47 occurs only inside other rules
    list(series = ecg0606, w_size = 100,
         discords = data.frame(rule_id = c(5L, 47L), start = c(419L, 1715L),
                               end = c(524L, 1874L),
                               nn_distance = c(0.09949232590865081, 0.05121151890025618))),
    # the two occurrences of rule 8 tie, and the one that comes first wins
    list(series = rw300, w_size = 20,
         discords = data.frame(rule_id = c(8L, 8L), start = c(51L, 278L),
                               end = c(72L, 300L),
                               nn_distance = c(0.19514458200493415, 0.19514458200493415)))
  )
  for (row in rows) {
    got <- find_discords_rra(row$series, row$w_size, 4, 4, "exact", 0.01, 2, seed = 0L,
                             grammar = "sequitur")
    # the distances are GrammarViz's; another compiler may differ in the last bits
    expect_equal(got[names(row$discords)], row$discords, tolerance = 1e-12,
                 info = paste("w_size", row$w_size))
  }
})

test_that("grammar and the tokens of a Sequitur string are checked", {
  rra <- function(nr_strategy, grammar, series = ecg0606) {
    find_discords_rra(series, 100, 4, 4, nr_strategy, 0.01, 1, grammar = grammar)
  }
  msg <- function(got) {
    paste0("'grammar' must be one of \"repair\" or \"sequitur\", got ", got)
  }
  expect_error(rra("none", "Sequitur"), msg("\"Sequitur\""), fixed = TRUE)
  expect_error(rra("none", NA), msg("NA"), fixed = TRUE)
  expect_error(rra("none", NA_character_), msg("NA"), fixed = TRUE)
  expect_error(rra("none", c("repair", "sequitur")), msg("a vector of length 2"),
               fixed = TRUE)
  expect_error(rra("none", character(0)), msg("a vector of length 0"), fixed = TRUE)
  # a factor and NULL are no strings
  expect_error(rra("none", factor("sequitur")), msg("an object of type integer"),
               fixed = TRUE)
  expect_error(rra("none", NULL), msg("an object of type NULL"), fixed = TRUE)
  # grammar is checked last
  expect_error(rra("EXACT", "Sequitur"), "'nr_strategy' must be one of", fixed = TRUE)
  expect_error(rra("none", "Sequitur", rep(NA_real_, 300)),
               "'series' holds only NaN or NA", fixed = TRUE)

  # the tokens jmotif-gi rejects (GIUtils.checkTokens). Position 3 counts the empty token
  # between the two spaces; jmotif-gi skips it and reports 2.
  reserved <- c("aR$ a" = "token \"aR$\" at position 0 contains R",
                "a a  $b" = "token \"$b\" at position 3 contains $ or \\",
                "a\\b c" = "token \"a\\b\" at position 0 contains $ or \\",
                "+0100000 a" =
                  "token \"+0100000\" at position 0 is an integer of 100000 or more")
  for (str in names(reserved)) {
    expect_error(str_to_sequitur_grammar(str), reserved[[str]], fixed = TRUE)
  }
  # and four it accepts: five digits after the zero, six letters, a minus sign, six zeros
  expect_error(str_to_sequitur_grammar("099999 abcder -100000 000000"), NA)
})
