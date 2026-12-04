# RePair substitutes the occurrences of a digram left to right, as Java GI's NewRepair
# does, and among equally frequent digrams it takes the one whose leftmost occurrence
# comes first. 1.3.3 substituted right to left and broke ties in std::unordered_map
# order.

grammar_summary <- function(s) {
  g <- str_to_repair_grammar(s)
  c(paste0("R0=", trimws(g[[1]]$rule_string)),
    vapply(g[-1], function(r) {
      paste0(r$rule_name, "=", trimws(r$expanded_rule_string), " @",
             paste(r$rule_interval_starts, collapse = ","))
    }, ""))
}

expand_r0 <- function(g) {
  expansions <- vapply(g[-1], function(r) trimws(r$expanded_rule_string), "")
  names(expansions) <- vapply(g[-1], function(r) r$rule_name, "")
  toks <- strsplit(trimws(g[[1]]$rule_string), " ")[[1]]
  paste(ifelse(toks %in% names(expansions), expansions[toks], toks), collapse = " ")
}

test_that("overlapping runs are substituted left to right", {
  # 1.3.3: "a R1" with R1 at 1, "R1 R1" with R1 at 2,0, "a R1 R1" with R1 at 3,1
  expect_equal(grammar_summary("a a a"), c("R0=R1 a", "R1=a a @0"))
  expect_equal(grammar_summary("a a a a"), c("R0=R1 R1", "R1=a a @0,2"))
  expect_equal(grammar_summary("a a a a a"), c("R0=R1 R1 a", "R1=a a @0,2"))
  expect_equal(grammar_summary("a b a b a b"),
               c("R0=R2 R1", "R1=a b @0,2,4", "R2=a b a b @0"))
})

test_that("every rule expands back to the input at each occurrence", {
  set.seed(11)
  inputs <- c(replicate(20, paste(sample(c("a", "b", "c"), 60, replace = TRUE), collapse = " ")),
              "a a a a a a a", "a b a b a b a b a",
              paste(unlist(sax_via_window(ecg0606, 100, 4, 4, "none", 0.01)), collapse = " "))
  for (s in inputs) {
    g <- str_to_repair_grammar(s)
    tok <- strsplit(s, " ")[[1]]
    expect_equal(expand_r0(g), s)
    for (r in g[-1]) {
      # occurrences are recorded in substitution order, so they ascend
      expect_false(is.unsorted(r$rule_interval_starts, strictly = TRUE))
      for (k in seq_along(r$rule_interval_starts)) {
        span <- tok[(r$rule_interval_starts[k]:r$rule_interval_ends[k]) + 1]
        expect_equal(paste(span, collapse = " "), trimws(r$expanded_rule_string))
      }
    }
  }
})

test_that("equally frequent digrams are taken in order of first occurrence", {
  # 'c d' (at 0 and 9) and 'a b' (at 3 and 6) both occur twice
  g <- str_to_repair_grammar("c d x a b y a b z c d")
  expect_equal(trimws(g[[2]]$expanded_rule_string), "c d")
  expect_equal(trimws(g[[3]]$expanded_rule_string), "a b")
  g <- str_to_repair_grammar("a b x c d y c d z a b")
  expect_equal(trimws(g[[2]]$expanded_rule_string), "a b")
  expect_equal(trimws(g[[3]]$expanded_rule_string), "c d")
  g <- str_to_repair_grammar("p q r s p q r s")
  expect_equal(trimws(g[[2]]$expanded_rule_string), "p q")
  # 'a b' (at 4 and 6) and 'b a' (at 5 and 7); 1.3.3 with libstdc++ took 'b a'
  g <- str_to_repair_grammar("b c d a a b a b a d")
  expect_equal(trimws(g[[2]]$expanded_rule_string), "a b")
})

test_that("the rw300 seed 152 tie goes to the digram that occurs first", {
  # SAX string (w 30, paa 4, alphabet 4, "exact") of jmotif-conformance rw300_seed152.
  # 'abcd accd' (first at 38) and 'aacd abcd' (first at 42) tie at 4 occurrences and
  # overlap at token 92; 'abcd accd' becomes R1. saxpy with the same rule agrees.
  s <- paste(
    "dcab ccab ccbb ccba ccca dcca dcba ddba ddaa dcba dbba dcba dcaa ddab dcab dcac dbac daac",
    "dabc dacb cbcb cbda ccda cdda cdca cdba ddaa dcba dbba dcba dcaa dcab dbab dbbb dabb dacc",
    "cacc bbcc abcd accd abcd abbd aacd abcd aacd abcd abdd acdc abdc acdc accb bccb bdca ccba",
    "dcbb dcab dcac dbac dbbc dabc cabc cacd bacd abcd aadd abdd abcd accd abcd accd abcd aacd",
    "abcd abdc acdb accb bdcb bdca cdca cdba dcba dcaa dcba dbba dbbb dbac cbad bbad bbbd babd",
    "bacd aacd abcd accd acdc abdb acdc accc bccb bdbb bdba ccca dcba dbbb dbab dcac ccac bbbd",
    "bacd cacc cadb")
  g <- str_to_repair_grammar(s)
  expect_equal(trimws(g[[2]]$expanded_rule_string), "abcd accd")
  expect_equal(g[[2]]$rule_interval_starts, c(38, 66, 68, 92))
  expect_equal(expand_r0(g), s)
})

test_that("grammars equal Java GI's on inputs without ties", {
  # R0 and every rule (expansion, occurrences in order) from jmotif-gi 676fe03
  # RePairFactory.buildGrammar. No two digrams share the top frequency at any step.
  expect_equal(grammar_summary("a b a b a b a b"),
               c("R0=R2 R2", "R1=a b @0,2,4,6", "R2=a b a b @0,4"))
  expect_equal(grammar_summary("c c c c u1 a a a u2 a a a a u3"),
               c("R0=R2 R2 u1 R1 a u2 R1 R1 u3", "R1=a a @5,9,11", "R2=c c @0,2"))
  expect_equal(grammar_summary("a a a a a u1 c c u2 c c c u3 c c c c c u4"),
               c("R0=R2 R2 a u1 R1 u2 R3 u3 R1 R3 u4", "R1=c c @6,9,13,15", "R2=a a @0,2",
                 "R3=c c c @9,15"))
  expect_equal(grammar_summary("c c c c c c c c c u1 c c c c c u2"),
               c("R0=R2 R3 u1 R3 u2", "R1=c c @0,2,4,6,10,12", "R2=c c c c @0,4,10",
                 "R3=c c c c c @4,10"))
})

test_that("ties that arise after a substitution go to the leftmost digram", {
  # In both strings an earlier substitution moves the leftmost occurrence of a digram
  # that later ties, so the queue must keep each digram's leftmost occurrence current.
  # Grammars equal saxpy's (seninp/saxpy#30, c09a486).
  expect_equal(grammar_summary("a b a a b a b b b b b"),
               c("R0=R3 R3 R1 R1 b", "R1=b b @6,8", "R2=a b @0,3", "R3=a b a @0,3"))
  expect_equal(grammar_summary("a b b a a b b b b b a a b a b a a b"),
               c("R0=R1 b R2 R3 R3 R2 R1 R2", "R1=a b @0,4,11,13,16", "R2=a a b @3,10,15",
                 "R3=b b @6,8"))
})
