word_error <- function(where, row = 2L) {
  paste("the word in row", row, "of", where, "must be a non-missing, non-empty ASCII string")
}

bad_words <- function() {
  utf8 <- "\xc3\xa9"
  Encoding(utf8) <- "UTF-8"
  latin1 <- "\xe9"
  Encoding(latin1) <- "latin1"
  list(NA_character_, "", utf8, latin1, "abcd\x80efgh", "abcdefgh\xff")
}
