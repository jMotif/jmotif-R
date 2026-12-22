# Each of the first three series has two windows whose nearest-neighbour distances
# lie within one ulp of each other. A compiler that fuses the multiply and add of the distance loop
# into one FMA moves one of them by one ulp, and the search returns the other
# window: Apple clang on arm64 gave 141, 129 and 159. The positions are those of
# jmotif-sax (Java) master (2.0.4-SNAPSHOT); the released 2.0.3 gives other positions for
# these series. The distances are those of a build without FMA, as hex floats.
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

# walk14 (a random walk, 400 points, window 20) has no near tie: a build that fuses
# keeps brute force's discord where it is but changes the last bits of its NN distance,
# to 0x1.27a939cc36a6cp+2 (Apple clang and gcc 15 on arm64, gcc on x86-64 with FMA).
# 1.4.0's RRA discord, 0-6, had 0x1.b61220c4cf2d9p-3 on those builds (unfused ...dbp-3);
# 0-6 is a start stretch shorter than the window and no longer a candidate. RRA now
# reports 256-277, 1.4.0's second discord, with the same bits as 1.4.0. A fused build
# (Apple clang 21 on arm64, -ffp-contract=fast, the pragma removed) gives the same RRA
# bits, measured on 2026-12-22; that holds by the rounding of this input, not by design,
# for that build changes 497 of 2,929 battery calls. gcc on arm64 is not measured. The
# three cases above keep their NN bits when fused, and none of them calls RRA.
test_that("brute force returns the unfused NN distance on walk14, RRA its pinned one", {
  ts <- fp_contract_series("walk14")
  expect_length(ts, 400)
  bf <- find_discords_brute_force(ts, 20, 1, 0.01)
  expect_equal(bf$position[1], 80)
  expect_identical(bf$nn_distance[1], as.numeric("0x1.27a939cc36a6dp+2"),
                   info = sprintf("%a", bf$nn_distance[1]))
  rra <- find_discords_rra(ts, 20, 4, 4, "none", 0.01, 1, 0)
  expect_equal(rra$start[1], 256)
  expect_equal(rra$end[1], 277)
  expect_identical(rra$nn_distance[1], as.numeric("0x1.7b11c20fe3af2p-3"),
                   info = sprintf("%a", rra$nn_distance[1]))
})
