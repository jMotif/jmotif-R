dat <- read.table(textConnection(
  gsub("\n", " ", "0 0 0 0 0 -0.270340178359072 -0.367828308500142
       0.666980581124872 1.87088147328446
       2.14548907684624 -0.480859313143032 -0.72911654245842 -0.490308602315934 -0.66152028906509
       -0.221049033806403 0.367003418871239 0.631073992586373 0.0487728723414486 0.762655178750436
       0.78574757843331 0.338239686422963 0.784206454089066 -2.14265084073625 2.11325193044223
       0.186018356196443 0 0 0 0 0 0 0 0 0 0 0.519132472499234 -2.604783141655
       -0.244519550114012 -1.6570790528784 3.34184602886343 2.10361226260999 1.9796808733979
       -0.822247322003058 1.06850578033292 -0.678811824405992 0.804225748913681 0.57363964388698
       0.437113583759113 0.437208643628268 0.989892093383503 1.76545983424176 0.119483882364649
       -0.222311941138971 -0.74669456611669 -0.0663660879732063 0 0 0 0 0")
  ), as.is = TRUE)

strategy_words <- list(
  none = c("bca", "abc", "bbb"),
  mindist = c("bca", "aac", "acb")
)

for (strategy in names(strategy_words)) {
  test_that(paste("wordbag with", strategy, "strategy"), {

    sax1 <- sax_via_window(t(dat), 6, 3, 3, strategy, 0.01)
    words <- table(matrix(unlist(sax1), ncol = 1, byrow = TRUE)[, 1])

    wb1 <- series_to_wordbag(t(dat), 6, 3, 3, strategy, 0.01)
    expect_type(wb1$counts, "integer")

    for (w in strategy_words[[strategy]]) {
      expect_equal(as.numeric(words[names(words) == w]),
                   wb1[wb1$words == w, ]$counts)
    }

    wb2 <- manyseries_to_wordbag(t(t(rbind(dat, dat))), 6, 3, 3, strategy, 0.01)
    expect_type(wb2$counts, "integer")

    w_double <- strategy_words[[strategy]][3]
    expect_equal(wb1[wb1$words == w_double, ]$counts * 2,
                 wb2[wb2$words == w_double, ]$counts)

  })
}

test_that("bags and models keep automatic row names", {
  empty <- manyseries_to_wordbag(matrix(numeric(0), 0, 100), 20, 3, 3, "none", 0.01)
  expect_identical(.row_names_info(empty, 0L), integer(0))
  model <- bags_to_tfidf(list(one = data.frame(words = "abc", counts = 1L), two = empty))
  expect_identical(.row_names_info(model, 0L), c(NA_integer_, -1L))
  bag <- series_to_wordbag(ecg0606[1:100], 20, 3, 3, "none", 0.01)
  expect_identical(.row_names_info(bag, 0L), c(NA_integer_, -10L))
  many <- manyseries_to_wordbag(rbind(ecg0606[1:100], ecg0606[101:200]), 20, 3, 3, "none", 0.01)
  expect_identical(.row_names_info(many, 0L), c(NA_integer_, -14L))
})

test_that("word-bag exports honor threshold 0.001 and alphabet 4 with PAA 3", {
  b_thr <- series_to_wordbag((1:100) / 1000, 20L, 3L, 3L, "exact", 0.001)
  expect_identical(b_thr$words, "abc")
  expect_identical(b_thr$counts, 1L)
  b_many_thr <- manyseries_to_wordbag(rbind((1:100) / 1000), 20L, 3L, 3L, "exact", 0.001)
  expect_identical(b_many_thr$words, "abc")
  expect_identical(b_many_thr$counts, 1L)
  b_alpha <- manyseries_to_wordbag(rbind(1:100), 20L, 3L, 4L, "exact", 0.01)
  expect_identical(b_alpha$words, "acd")
  expect_identical(b_alpha$counts, 1L)
})
