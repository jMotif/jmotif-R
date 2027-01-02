test_that(".Call() takes the native routines by symbol only", {
  # R-devel's check of native routine registration reads these two fields of the
  # namespace's library.
  dll <- getNamespaceInfo("jmotif", "DLLs")[["jmotif"]]
  expect_false(dll[["dynamicLookup"]])
  skip_if(getRversion() < "4.4.0", "R before 4.4.0 does not report forceSymbols")
  expect_true(dll[["forceSymbols"]])
})
