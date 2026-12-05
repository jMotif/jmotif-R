# Each series has two windows whose nearest-neighbour distances lie within one ulp
# of each other. A compiler that fuses the multiply and add of the distance loop
# into one FMA moves one of them by one ulp, and the search returns the other
# window: Apple clang on arm64 gave 141, 129 and 159. The positions are those of
# jmotif-sax (Java); the distances are those of a build without FMA, as hex floats.
# The series are stored as hex floats too, so they load exactly.
fp_contract_cases <- data.frame(
  name = c("issue32", "bump18", "bump36"),
  w_size = c(20, 19, 29),
  position = c(143, 128, 150),
  nn_hex = c("0x1.6355e1ab83f88p+2", "0x1.2aa188fe440a6p+2", "0x1.500c666231708p+2"),
  stringsAsFactors = FALSE
)

fp_contract_series <- function(name) {
  as.numeric(readLines(test_path("fixtures", paste0("fp_contract_", name, ".txt"))))
}

test_that("brute force returns Java's discord and NN distance on near-tied windows", {
  for (i in seq_len(nrow(fp_contract_cases))) {
    cs <- fp_contract_cases[i, ]
    ts <- fp_contract_series(cs$name)
    expect_length(ts, 300)
    r <- find_discords_brute_force(ts, cs$w_size, 1, 0.01)
    expect_equal(r$position[1], cs$position, info = cs$name)
    expect_identical(r$nn_distance[1], as.numeric(cs$nn_hex),
                     info = paste(cs$name, sprintf("%a", r$nn_distance[1])))
  }
})

test_that("HOT-SAX returns Java's discord and NN distance on near-tied windows", {
  for (i in seq_len(nrow(fp_contract_cases))) {
    cs <- fp_contract_cases[i, ]
    ts <- fp_contract_series(cs$name)
    for (seed in c(0, 7, 99)) {
      r <- find_discords_hotsax(ts, cs$w_size, 4, 4, 0.01, 1, seed)
      what <- paste(cs$name, "seed", seed)
      expect_equal(r$position[1], cs$position, info = what)
      expect_identical(r$nn_distance[1], as.numeric(cs$nn_hex),
                       info = paste(what, sprintf("%a", r$nn_distance[1])))
    }
  }
})
