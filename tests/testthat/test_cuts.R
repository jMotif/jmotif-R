test_that("testing the cuts points", {
  expect_error(alphabet_to_cuts(0))
  expect_error(alphabet_to_cuts(33))
  expect_equal(length(alphabet_to_cuts(3)), 3)
  expect_equal(alphabet_to_cuts(4)[3], 0)
  for (i in c(2:20)) {
    cuts <- alphabet_to_cuts(i)
    expect_equal(cuts[1], -Inf)
    expect_equal(length(cuts), i)
    expect_true(cuts[length(cuts)] < 2.0)
  }
})

# The cuts are the normal quantiles Phi^-1(k / a), correctly rounded, written in src/sax.cpp
# by tools/correct_cuts.py (mpmath, 60 digits). The bits are pinned as big-endian IEEE 754
# words (tools/correct_cuts.py hex). 1.3.3's cuts had 7 to 15 significant digits (-0.4307273
# for alphabet 3); the development version first took scipy's norm.ppf, which is off by 1 to 7
# ulp in 116 of the 190 cuts.
cut_bits <- list(
  `2` = c("0000000000000000"),
  `3` = c("bfdb91093bfdfa2a", "3fdb91093bfdfa2a"),
  `4` = c("bfe5956b87528a49", "0000000000000000", "3fe5956b87528a49"),
  `5` = c("bfeaee8fa73a1333", "bfd036d6c4a04b5a", "3fd036d6c4a04b5a", "3feaee8fa73a1333"),
  `6` = c("bfeef51e127b42d5", "bfdb91093bfdfa2a", "0000000000000000", "3fdb91093bfdfa2a", "3feef51e127b42d5"),
  `7` = c("bff114c4d463aeec", "bfe21c40b42d29fa", "bfc70aa534914bd2", "3fc70aa534914bd2", "3fe21c40b42d29fa", "3ff114c4d463aeec"),
  `8` = c("bff267d4c07b0567", "bfe5956b87528a49", "bfd464965bdc7eaf", "0000000000000000", "3fd464965bdc7eaf", "3fe5956b87528a49", "3ff267d4c07b0567"),
  `9` = c("bff387be2ca7a36c", "bfe878806bfb1d95", "bfdb91093bfdfa2a", "bfc1e206ee4e5574", "3fc1e206ee4e5574", "3fdb91093bfdfa2a", "3fe878806bfb1d95", "3ff387be2ca7a36c"),
  `10` = c("bff4813c36e26d32", "bfeaee8fa73a1333", "bfe0c7e39582c5fb", "bfd036d6c4a04b5a", "0000000000000000", "3fd036d6c4a04b5a", "3fe0c7e39582c5fb", "3feaee8fa73a1333", "3ff4813c36e26d32"),
  `11` = c("bff55ce3546fa682", "bfed12163c652e95", "bfe358c35e66e812", "bfd6520368a28633", "bfbd3b3f58cb6f71", "3fbd3b3f58cb6f71", "3fd6520368a28633", "3fe358c35e66e812", "3fed12163c652e95", "3ff55ce3546fa682"),
  `12` = c("bff620be73275123", "bfeef51e127b42d5", "bfe5956b87528a49", "bfdb91093bfdfa2a", "bfcaef514fb8e9ad", "0000000000000000", "3fcaef514fb8e9ad", "3fdb91093bfdfa2a", "3fe5956b87528a49", "3feef51e127b42d5", "3ff620be73275123"),
  `13` = c("bff6d135fb7fe6cd", "bff0523b74b3e5dd", "bfe78fe66614f36c", "bfe013add3da70a1", "bfd2c6c2134e201d", "bfb8b810bed0e85e", "3fb8b810bed0e85e", "3fd2c6c2134e201d", "3fe013add3da70a1", "3fe78fe66614f36c", "3ff0523b74b3e5dd", "3ff6d135fb7fe6cd"),
  `14` = c("bff77198fd4940fa", "bff114c4d463aeec", "bfe9551a7d5047d0", "bfe21c40b42d29fa", "bfd76e495b543bdd", "bfc70aa534914bd2", "0000000000000000", "3fc70aa534914bd2", "3fd76e495b543bdd", "3fe21c40b42d29fa", "3fe9551a7d5047d0", "3ff114c4d463aeec", "3ff77198fd4940fa"),
  `15` = c("bff80472b26be8ae", "bff1c5b8756c7b0f", "bfeaee8fa73a1333", "bfe3ef01ed20c880", "bfdb91093bfdfa2a", "bfd036d6c4a04b5a", "bfb56a3335628327", "3fb56a3335628327", "3fd036d6c4a04b5a", "3fdb91093bfdfa2a", "3fe3ef01ed20c880", "3feaee8fa73a1333", "3ff1c5b8756c7b0f", "3ff80472b26be8ae"),
  `16` = c("bff88bc1fbe1dabe", "bff267d4c07b0567", "bfec63812e37d718", "bfe5956b87528a49", "bfdf481cdb32cce8", "bfd464965bdc7eaf", "bfc422c1aadb2493", "0000000000000000", "3fc422c1aadb2493", "3fd464965bdc7eaf", "3fdf481cdb32cce8", "3fe5956b87528a49", "3fec63812e37d718", "3ff267d4c07b0567", "3ff88bc1fbe1dabe"),
  `17` = c("bff9091e9fdaf354", "bff2fd42f4d8d126", "bfedb98b6d3cac78", "bfe716b5e6a142ac", "bfe1531bc91b06b3", "bfd827308a211ed9", "bfcc8b85465204d2", "bfb2e3fc23bc9931", "3fb2e3fc23bc9931", "3fcc8b85465204d2", "3fd827308a211ed9", "3fe1531bc91b06b3", "3fe716b5e6a142ac", "3fedb98b6d3cac78", "3ff2fd42f4d8d126", "3ff9091e9fdaf354"),
  `18` = c("bff97dd303ec7e10", "bff387be2ca7a36c", "bfeef51e127b42d5", "bfe878806bfb1d95", "bfe2dcd267c679f0", "bfdb91093bfdfa2a", "bfd20fd4508257a3", "bfc1e206ee4e5574", "0000000000000000", "3fc1e206ee4e5574", "3fd20fd4508257a3", "3fdb91093bfdfa2a", "3fe2dcd267c679f0", "3fe878806bfb1d95", "3feef51e127b42d5", "3ff387be2ca7a36c", "3ff97dd303ec7e10"),
  `19` = c("bff9eaee65712815", "bff408ae7a638ea6", "bff00ce4e2228d1a", "bfe9bf40e8841434", "bfe446c7651928cc", "bfdeb0387ad36d44", "bfd581a61dc6c2c4", "bfc97f6dd3a5175e", "bfb0e6266f4dcdf2", "3fb0e6266f4dcdf2", "3fc97f6dd3a5175e", "3fd581a61dc6c2c4", "3fdeb0387ad36d44", "3fe446c7651928cc", "3fe9bf40e8841434", "3ff00ce4e2228d1a", "3ff408ae7a638ea6", "3ff9eaee65712815"),
  `20` = c("bffa515209676abd", "bff4813c36e26d32", "bff0953b2d85bb6b", "bfeaee8fa73a1333", "bfe5956b87528a49", "bfe0c7e39582c5fb", "bfd8a9172c6ccc4d", "bfd036d6c4a04b5a", "bfc015abc78e92d1", "0000000000000000", "3fc015abc78e92d1", "3fd036d6c4a04b5a", "3fd8a9172c6ccc4d", "3fe0c7e39582c5fb", "3fe5956b87528a49", "3feaee8fa73a1333", "3ff0953b2d85bb6b", "3ff4813c36e26d32", "3ffa515209676abd")
)

test_that("the cuts are the normal quantiles, bit for bit", {
  bits <- function(v) vapply(v, function(d) paste(writeBin(d, raw(), endian = "big"),
                                                  collapse = ""), "")
  for (a in 2:20) {
    expect_identical(bits(alphabet_to_cuts(a)[-1]), cut_bits[[as.character(a)]], info = paste("alphabet", a))
  }
})

test_that("a value between the old and the new cut changes its letter", {
  # the old cut for alphabet 3 was -0.4307273; the new one is -0.4307272992954575
  v <- -0.43072729999
  expect_identical(series_to_string(v, 3), "a")
  expect_identical(series_to_string(alphabet_to_cuts(3)[2], 3), "b")
})

from_bits <- function(h) readBin(as.raw(strtoi(substring(h, seq(1, 15, 2), seq(2, 16, 2)), 16L)),
                                 "double", endian = "big")

test_that("the cuts are symmetric about zero", {
  for (a in 2:20) {
    cuts <- alphabet_to_cuts(a)[-1]
    expect_identical(cuts, -rev(cuts), info = paste("alphabet", a))
  }
})

test_that("a value between scipy's cut and the correctly rounded one changes its letter", {
  # scipy's norm.ppf(2 / 3) is 0.43072729929545744, one ulp below the correctly rounded
  # 0.4307272992954575; the value lies below the new cut and takes the middle letter
  v <- from_bits("3fdb91093bfdfa29")
  expect_identical(series_to_string(c(-v, v), 3), "bb")
  expect_identical(series_to_string(from_bits("3fdb91093bfdfa2a"), 3), "c")
})
