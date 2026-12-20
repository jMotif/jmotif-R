# Exhaustive reference for the top RRA discord, built from exported functions only.
# Candidates are the grammar rule intervals plus the zero-coverage runs (including
# a run that reaches the end of the series), all in series coordinates, as in
# GrammarViz. A rule interval ends with the last window its last word stands for, as in
# jmotif-gi 2.2.0. A zero-coverage run is a candidate if it is at least max(2, paa)
# points long, and at least a window long if it starts at 0 or reaches the end. The nearest neighbour of a candidate is the closest interval whose
# start lies outside [start - length, end). A rule interval is a candidate only if an
# interval of its length starts outside that zone; zero-coverage runs always are.
#
# RRA's early abandoning never cuts the search for the winning candidate, so RRA's top
# discord equals this one whenever there is no tie (test_rra_exclusion.R checks 100
# random walks). Up to 1.3.3 RRA, like GrammarViz, skipped every interval that shared a
# start with a same-rule occurrence it had compared, and could miss a closer neighbour:
# set.seed(3); cumsum(rnorm(200)) with w 20, paa 3, alphabet 3, "none" gave 164-185
# (nn 0.2041668) from RRA and 116-137 (nn 0.200157) here.
rra_candidates <- function(ts, w, p, a, nr, thr = 0.01) {
  sax <- sax_via_window(ts, w, p, a, nr, thr)
  pos <- as.integer(names(sax))
  ord <- order(pos)
  pos <- pos[ord]
  words <- unlist(sax)[ord]
  g <- str_to_repair_grammar(paste(words, collapse = " "))
  # each word stands for the windows from its own up to the one before the next word's;
  # the last word for those up to the last window, length(ts) - w
  last_window <- c(pos[-1] - 1L, length(ts) - w)
  iv <- data.frame(start = integer(), end = integer(), rule = logical())
  for (r in g[-1]) {
    s <- pos[r$rule_interval_starts + 1]
    e <- last_window[r$rule_interval_ends + 1] + w
    iv <- rbind(iv, data.frame(start = s, end = e, rule = TRUE))
  }
  cover <- integer(length(ts))
  for (k in seq_len(nrow(iv))) {
    cover[(iv$start[k] + 1):iv$end[k]] <- cover[(iv$start[k] + 1):iv$end[k]] + 1L
  }
  runs <- rle(cover == 0)
  ends <- cumsum(runs$lengths)
  starts <- ends - runs$lengths
  # a run at either end of the series must also be a window long
  at_end <- starts == 0 | ends == length(ts)
  zero <- runs$values & runs$lengths >= ifelse(at_end, max(2, p, w), max(2, p))
  rbind(iv, data.frame(start = starts[zero], end = ends[zero], rule = rep(FALSE, sum(zero))))
}

# TRUE for the candidates RRA may report (see the top of this file)
rra_eligible <- function(iv) {
  vapply(seq_len(nrow(iv)), function(i) {
    len <- iv$end[i] - iv$start[i]
    zone <- max(0, iv$start[i] - len)
    !iv$rule[i] || any(iv$end - iv$start == len & (iv$start < zone | iv$start >= iv$end[i]))
  }, TRUE)
}

rra_span_dist <- function(ts, s1, e1, s2, e2, thr = 0.01) {
  x <- ts[(s1 + 1):e1]
  y <- ts[(s2 + 1):e2]
  len <- min(length(x), length(y))
  if (length(x) > len) x <- paa(x, len)
  if (length(y) > len) y <- paa(y, len)
  sqrt(sum((znorm(x, thr) - znorm(y, thr))^2)) / len
}

rra_top_reference <- function(ts, w, p, a, nr, thr = 0.01) {
  iv <- rra_candidates(ts, w, p, a, nr, thr)
  nn <- vapply(seq_len(nrow(iv)), function(k) {
    len <- iv$end[k] - iv$start[k]
    others <- which(iv$start < max(0, iv$start[k] - len) | iv$start >= iv$end[k])
    d <- vapply(others, function(j) rra_span_dist(ts, iv$start[k], iv$end[k],
                                                   iv$start[j], iv$end[j], thr), 0)
    if (length(d) == 0) Inf else min(d)
  }, 0)
  nn[!rra_eligible(iv)] <- Inf
  if (!any(is.finite(nn))) return(NULL)
  nn[!is.finite(nn)] <- -Inf
  best <- which.max(nn)
  list(start = iv$start[best], end = iv$end[best], nn_distance = nn[best],
       ties = sum(abs(nn - nn[best]) < 1e-12))
}

# The first k RRA discords by exhaustive search. Once a discord is reported, a candidate
# whose start lies in [start - length, end) of that discord is no longer a candidate; it
# remains a neighbour. A discord below 1e-9 ends the search.
rra_reference_k <- function(ts, w, p, a, nr, k, thr = 0.01) {
  iv <- rra_candidates(ts, w, p, a, nr, thr)
  nn <- vapply(seq_len(nrow(iv)), function(i) {
    len <- iv$end[i] - iv$start[i]
    others <- which(iv$start < max(0, iv$start[i] - len) | iv$start >= iv$end[i])
    d <- vapply(others, function(j) rra_span_dist(ts, iv$start[i], iv$end[i],
                                                   iv$start[j], iv$end[j], thr), 0)
    if (length(d) == 0) NA_real_ else min(d)
  }, 0)
  free <- !is.na(nn) & rra_eligible(iv)
  res <- data.frame(start = integer(), end = integer(), nn_distance = numeric(),
                    ties = integer())
  for (r in seq_len(k)) {
    if (!any(free)) break
    best <- which(free)[which.max(nn[free])]
    if (nn[best] < 1e-9) break
    res <- rbind(res, data.frame(start = iv$start[best], end = iv$end[best],
                                 nn_distance = nn[best],
                                 ties = sum(free & abs(nn - nn[best]) < 1e-12)))
    zone <- max(0, iv$start[best] - (iv$end[best] - iv$start[best]))
    free <- free & !(iv$start >= zone & iv$start < iv$end[best])
  }
  res
}
