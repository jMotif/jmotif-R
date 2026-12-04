sax_string = paste(
              unlist(sax_via_window(ecg0606, 160, 4, 4, "none", 0.001)),
              collapse = " "
             )

test_that("find discord with HOT SAX", {

  grammar <- str_to_repair_grammar(sax_string)

  # pad both ends so that a rule at the start of R0 matches " R<i> " too (with left-to-right
  # substitution R0 can start with a rule, and the loop below then never ended)
  uncompressed_R0 = paste(" ", grammar[[1]]$rule_string, " ", sep = "")

  passes <- 0
  while (grepl("R", uncompressed_R0) && passes < length(grammar)) {
    passes <- passes + 1
    for (i in c(2:length(grammar))) {
      uncompressed_R0 = gsub(
        paste(" R", i - 1, " ", sep = ""),
        paste(" ", grammar[[i]]$expanded_rule_string, " ", sep = ""),
        uncompressed_R0
      )
    }
  }

  expect_equal(sax_string, trimws(uncompressed_R0))

})
