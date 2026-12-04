# Exhaustive reference for the top RRA discord, built from exported functions only.
# Candidates are the grammar rule intervals plus the zero-coverage runs (including
# a run that reaches the end of the series), all in series coordinates, as in
# GrammarViz. The nearest neighbour of a candidate is the closest interval whose
# start lies outside [start - length, end).
#
# RRA's early abandoning never cuts the search for the winning candidate, but
# RRA, like GrammarViz, marks the start of each same-rule occurrence as visited
# and then skips any other interval that starts there. When two candidates share
# a start, RRA can miss a closer neighbour and its top discord can differ from
# this one: set.seed(3); cumsum(rnorm(200)) with w 20, paa 3, alphabet 3, "none"
# gives 164-185 (nn 0.2042) from RRA and 179-200 (nn 0.1990) here, on master as
# well. The test seeds were chosen where the two agree: some have candidates
# that share a start, but the skip does not change the top discord there.
rra_candidates <- function(ts, w, p, a, nr, thr = 0.01) {
  sax <- sax_via_window(ts, w, p, a, nr, thr)
  pos <- as.integer(names(sax))
  ord <- order(pos)
  pos <- pos[ord]
  words <- unlist(sax)[ord]
  g <- str_to_repair_grammar(paste(words, collapse = " "))
  iv <- data.frame(start = integer(), end = integer())
  for (r in g[-1]) {
    s <- pos[r$rule_interval_starts + 1]
    e <- pos[r$rule_interval_ends + 1] + w
    iv <- rbind(iv, data.frame(start = s, end = e))
  }
  cover <- integer(length(ts))
  for (k in seq_len(nrow(iv))) {
    cover[(iv$start[k] + 1):iv$end[k]] <- cover[(iv$start[k] + 1):iv$end[k]] + 1L
  }
  runs <- rle(cover == 0)
  ends <- cumsum(runs$lengths)
  starts <- ends - runs$lengths
  zero <- runs$values & runs$lengths >= max(2, p)
  rbind(iv, data.frame(start = starts[zero], end = ends[zero]))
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
  if (!any(is.finite(nn))) return(NULL)
  nn[!is.finite(nn)] <- -Inf
  best <- which.max(nn)
  list(start = iv$start[best], end = iv$end[best], nn_distance = nn[best],
       ties = sum(abs(nn - nn[best]) < 1e-12))
}
