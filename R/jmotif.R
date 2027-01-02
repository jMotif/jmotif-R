#' @useDynLib jmotif, .registration = TRUE
#' @importFrom Rcpp sourceCpp
NULL

#' Generates a SAX MinDist distance matrix (i.e. the "lookup table") for a given alphabet size.
#'
#' @param a_size the desired alphabet size (a value between 2 and 20, inclusive)
#' @return Returns a distance matrix (for SAX minDist) for a specified alphabet size
#' @export
#' @references Lonardi, S., Lin, J., Keogh, E., Patel, P.,
#' Finding motifs in time series.
#' In Proc. of the 2nd Workshop on Temporal Data Mining (pp. 53-68).
#' @examples
#' sax_distance_matrix(5)
sax_distance_matrix <- function(a_size) {
  if (a_size > 1 && a_size <= 20) {
    cutlines <- jmotif::alphabet_to_cuts(a_size)[2:a_size]
    distance_matrix <- matrix(rep(0, a_size * a_size), byrow = TRUE, nrow = a_size, ncol = a_size)
    i <- 1
    while (i <= a_size) {
      # the min_dist for adjacent symbols are 0, so we start with i+2
      j <- i + 2
      while (j <= a_size) {
        # square the distance now for future use
        distance_matrix[i, j] <- (cutlines[i] - cutlines[j - 1]) * (cutlines[i] - cutlines[j - 1])
        # the distance matrix is symmetric
        distance_matrix[j, i] <- distance_matrix[i, j]
        j <- j + 1
      }
      i <- i + 1
    }
    distance_matrix
  } else {
    stop(paste("unable to get a distance matrix for the alphabet size", a_size))
  }
}

#' Computes the mindist value for two strings
#'
#' @param str1 the first string: one string such as \code{"abc"}, or a vector of letters such
#'   as \code{c("a", "b", "c")}
#' @param str2 the second string, in either form
#' @param alphabet_size the used alphabet size
#' @param compression_ratio the distance compression ratio, n / w (the series length divided
#'   by the PAA size)
#' @return Returns the distance between strings
#' @export
#' @references Lonardi, S., Lin, J., Keogh, E., Patel, P.,
#' Finding motifs in time series.
#' In Proc. of the 2nd Workshop on Temporal Data Mining (pp. 53-68).
#' @examples
#' str1 <- c('a', 'b', 'c')
#' str2 <- c('c', 'b', 'a')
#' min_dist(str1, str2, 3)
#' min_dist("abc", "cba", 3)
min_dist <- function(str1, str2, alphabet_size, compression_ratio = 1) {
  # one letter per element: "abc" and c("a", "b", "c") are the same string
  str1 <- unlist(strsplit(str1, "", fixed = TRUE))
  str2 <- unlist(strsplit(str2, "", fixed = TRUE))
  if (length(str1) != length(str2)) {
    stop("error: the strings must have equal length")
  } else {
    # str2 is converted only when str1 is in range, so an error in str1 comes first
    i1 <- letters_to_idx(str1)
    if (any(i1 > alphabet_size) ||
          any((i2 <- letters_to_idx(str2)) > alphabet_size) ||
          any(i1 < 1) || any(i2 < 1)) {
      stop("error: some symbol(s) in the string(s) exceed(s) the alphabet size!")
    } else {
      # the lookup table already holds squared distances
      dist_table <- sax_distance_matrix(alphabet_size)
      sqrt(compression_ratio *
             sum(dist_table[cbind(i1, i2)]))
    }
  }
}

#' Computes the cosine distance between numeric vectors (1 minus cosine similarity).
#'
#' @details For a row norm above about 1.34e154 its square overflows: identical rows
#' give \code{NaN}, and such a row paired with another gives distance 1 when their dot
#' product stays finite. Entries below about 1.5e-154 have subnormal squares, and the
#' distance loses accuracy (for example, rows \code{(x, 0)} and \code{(3x, 4x)}, whose
#' distance is 0.4, give 0.3936 at \code{x = 1e-161} and 0.5528 at \code{x = 2e-162}).
#' From about 1.57e-162 down an entry's square is zero, and identical rows of such
#' entries give distance 1.
#' @param m the data matrix (rows are vectors).
#' @return A \code{dist} object of pairwise cosine distances.
#' @export
#' @examples
#' a <- c(2, 1, 0, 2, 0, 1, 1, 1)
#' b <- c(2, 1, 1, 1, 1, 0, 1, 1)
#' sim <- cosine_dist(rbind(a,b))
cosine_dist <- function(m) {
  norms_sq <- rowSums(m ^ 2)
  product <- norms_sq %*% t(norms_sq)
  dot <- m %*% t(m)
  sim <- dot / sqrt(product)
  sim[product == 0] <- 0
  # Preserve ordinary rounding. A product can overflow or underflow even
  # when both squared norms are representable.
  pairs <- which(is.infinite(product) | product < .Machine$double.xmin, arr.ind = TRUE)
  if (nrow(pairs)) {
    norms <- sqrt(norms_sq)
    positive <- norms[pairs[, 1]] > 0 & norms[pairs[, 2]] > 0
    pairs <- pairs[positive, , drop = FALSE]
    sim[pairs] <- dot[pairs] / norms[pairs[, 1]] / norms[pairs[, 2]]
  }
  stats::as.dist(1 - sim)
}
