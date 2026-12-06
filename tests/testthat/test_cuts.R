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

# The cuts are the normal quantiles scipy.stats.norm.ppf(k / a) gives, written in
# src/sax.cpp by tools/normal_cuts.py; jmotif-sax (Java) and saxpy hold the same doubles.
# The bits are pinned as big-endian IEEE 754 words (tools/normal_cuts.py hex). 1.3.3's
# cuts had 7 to 15 significant digits (-0.4307273 for alphabet 3).
cut_bits <- list(
  `2` = c("0000000000000000"),
  `3` = c("bfdb91093bfdfa2b", "3fdb91093bfdfa29"),
  `4` = c("bfe5956b87528a49", "0000000000000000", "3fe5956b87528a49"),
  `5` = c("bfeaee8fa73a1333", "bfd036d6c4a04b59", "3fd036d6c4a04b59", "3feaee8fa73a1334"),
  `6` = c("bfeef51e127b42d5", "bfdb91093bfdfa2b", "0000000000000000", "3fdb91093bfdfa29", "3feef51e127b42d5"),
  `7` = c("bff114c4d463aeeb", "bfe21c40b42d29fb", "bfc70aa534914bd5", "3fc70aa534914bd0", "3fe21c40b42d29fb", "3ff114c4d463aeea"),
  `8` = c("bff267d4c07b0566", "bfe5956b87528a49", "bfd464965bdc7eaf", "0000000000000000", "3fd464965bdc7eaf", "3fe5956b87528a49", "3ff267d4c07b0566"),
  `9` = c("bff387be2ca7a36e", "bfe878806bfb1d95", "bfdb91093bfdfa2b", "bfc1e206ee4e5577", "3fc1e206ee4e5577", "3fdb91093bfdfa29", "3fe878806bfb1d95", "3ff387be2ca7a36c"),
  `10` = c("bff4813c36e26d32", "bfeaee8fa73a1333", "bfe0c7e39582c5fc", "bfd036d6c4a04b59", "0000000000000000", "3fd036d6c4a04b59", "3fe0c7e39582c5fa", "3feaee8fa73a1334", "3ff4813c36e26d32"),
  `11` = c("bff55ce3546fa683", "bfed12163c652e95", "bfe358c35e66e812", "bfd6520368a28633", "bfbd3b3f58cb6f74", "3fbd3b3f58cb6f6a", "3fd6520368a28633", "3fe358c35e66e812", "3fed12163c652e97", "3ff55ce3546fa680"),
  `12` = c("bff620be73275122", "bfeef51e127b42d5", "bfe5956b87528a49", "bfdb91093bfdfa2b", "bfcaef514fb8e9ac", "0000000000000000", "3fcaef514fb8e9b1", "3fdb91093bfdfa29", "3fe5956b87528a49", "3feef51e127b42d5", "3ff620be73275122"),
  `13` = c("bff6d135fb7fe6ce", "bff0523b74b3e5dc", "bfe78fe66614f36b", "bfe013add3da70a1", "bfd2c6c2134e201c", "bfb8b810bed0e85a", "3fb8b810bed0e85a", "3fd2c6c2134e201f", "3fe013add3da70a1", "3fe78fe66614f36d", "3ff0523b74b3e5dc", "3ff6d135fb7fe6ce"),
  `14` = c("bff77198fd4940fc", "bff114c4d463aeeb", "bfe9551a7d5047d0", "bfe21c40b42d29fb", "bfd76e495b543bdd", "bfc70aa534914bd5", "0000000000000000", "3fc70aa534914bd0", "3fd76e495b543be0", "3fe21c40b42d29fb", "3fe9551a7d5047d0", "3ff114c4d463aeea", "3ff77198fd4940fc"),
  `15` = c("bff80472b26be8af", "bff1c5b8756c7b0e", "bfeaee8fa73a1333", "bfe3ef01ed20c880", "bfdb91093bfdfa2b", "bfd036d6c4a04b59", "bfb56a3335628327", "3fb56a3335628327", "3fd036d6c4a04b59", "3fdb91093bfdfa29", "3fe3ef01ed20c87f", "3feaee8fa73a1334", "3ff1c5b8756c7b0e", "3ff80472b26be8af"),
  `16` = c("bff88bc1fbe1dabe", "bff267d4c07b0566", "bfec63812e37d717", "bfe5956b87528a49", "bfdf481cdb32cce8", "bfd464965bdc7eaf", "bfc422c1aadb2493", "0000000000000000", "3fc422c1aadb2493", "3fd464965bdc7eaf", "3fdf481cdb32cce8", "3fe5956b87528a49", "3fec63812e37d717", "3ff267d4c07b0566", "3ff88bc1fbe1dabe"),
  `17` = c("bff9091e9fdaf354", "bff2fd42f4d8d128", "bfedb98b6d3cac77", "bfe716b5e6a142ad", "bfe1531bc91b06b3", "bfd827308a211ed9", "bfcc8b85465204d4", "bfb2e3fc23bc9932", "3fb2e3fc23bc9932", "3fcc8b85465204d4", "3fd827308a211edb", "3fe1531bc91b06b5", "3fe716b5e6a142ac", "3fedb98b6d3cac77", "3ff2fd42f4d8d128", "3ff9091e9fdaf353"),
  `18` = c("bff97dd303ec7e11", "bff387be2ca7a36e", "bfeef51e127b42d5", "bfe878806bfb1d95", "bfe2dcd267c679f0", "bfdb91093bfdfa2b", "bfd20fd4508257a3", "bfc1e206ee4e5577", "0000000000000000", "3fc1e206ee4e5577", "3fd20fd4508257a5", "3fdb91093bfdfa29", "3fe2dcd267c679f0", "3fe878806bfb1d95", "3feef51e127b42d5", "3ff387be2ca7a36c", "3ff97dd303ec7e0e"),
  `19` = c("bff9eaee65712816", "bff408ae7a638ea7", "bff00ce4e2228d19", "bfe9bf40e8841434", "bfe446c7651928cd", "bfdeb0387ad36d46", "bfd581a61dc6c2c5", "bfc97f6dd3a51760", "bfb0e6266f4dcdf7", "3fb0e6266f4dcded", "3fc97f6dd3a51760", "3fd581a61dc6c2c3", "3fdeb0387ad36d46", "3fe446c7651928cc", "3fe9bf40e8841434", "3ff00ce4e2228d19", "3ff408ae7a638ea7", "3ff9eaee65712815"),
  `20` = c("bffa515209676abe", "bff4813c36e26d32", "bff0953b2d85bb6c", "bfeaee8fa73a1333", "bfe5956b87528a49", "bfe0c7e39582c5fc", "bfd8a9172c6ccc4f", "bfd036d6c4a04b59", "bfc015abc78e92d0", "0000000000000000", "3fc015abc78e92d5", "3fd036d6c4a04b59", "3fd8a9172c6ccc4f", "3fe0c7e39582c5fa", "3fe5956b87528a49", "3feaee8fa73a1334", "3ff0953b2d85bb6c", "3ff4813c36e26d32", "3ffa515209676abb")
)

test_that("the cuts are the normal quantiles, bit for bit", {
  bits <- function(v) vapply(v, function(d) paste(writeBin(d, raw(), endian = "big"),
                                                  collapse = ""), "")
  for (a in 2:20) {
    expect_identical(bits(alphabet_to_cuts(a)[-1]), cut_bits[[as.character(a)]], info = paste("alphabet", a))
  }
})

test_that("a value between the old and the new cut changes its letter", {
  # the old cut for alphabet 3 was -0.4307273; the new one is -0.43072729929545756
  v <- -0.43072729999
  expect_identical(series_to_string(v, 3), "a")
  expect_identical(series_to_string(alphabet_to_cuts(3)[2], 3), "b")
})
