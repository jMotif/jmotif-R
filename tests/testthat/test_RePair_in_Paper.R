str <- "abc abc cba cba bac xxx abc abc cba cba bac"

test_that("RePair test #1", {

  grammar <- str_to_repair_grammar(str)

  expect_equal("R4 xxx R4", grammar[[1]]$rule_string)

  # rule_string is the right-hand side, as in the README table; up to 1.3.3 it repeated
  # the rule name ("R3")
  expect_equal(grammar[[2]]$rule_string, "abc abc")
  expect_equal(grammar[[3]]$rule_string, "R1 cba")
  expect_equal(grammar[[4]]$rule_string, "R2 cba")
  expect_equal(grammar[[5]]$rule_string, "R3 bac")

})
