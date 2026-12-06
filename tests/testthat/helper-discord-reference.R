# Exhaustive reference for brute-force and HOT-SAX discords, built from exported
# functions only. The nearest neighbour of the window at i is the closest z-normalized
# window at j with |i - j| >= w_size. The top discord has the largest nearest-neighbour
# distance (ties: the lowest index). Once a discord at i is reported, the windows that
# start in [i - w_size + 1, i + w_size - 1] are no longer candidates, but they remain
# neighbours. A discord below 1e-9 ends the search. Positions are 0-based, as the
# package reports them.
discord_reference <- function(ts, w, k, thr = 0.01) {
  n <- length(ts) - w + 1
  z <- lapply(seq_len(n), function(i) znorm(ts[i:(i + w - 1)], thr))
  nn <- vapply(seq_len(n), function(i) {
    j <- which(abs(seq_len(n) - i) >= w)
    if (length(j) == 0) return(NA_real_)
    min(vapply(j, function(jj) sqrt(sum((z[[i]] - z[[jj]])^2)), 0))
  }, 0)
  free <- !is.na(nn)
  res <- data.frame(nn_distance = numeric(), position = integer())
  for (r in seq_len(k)) {
    cand <- which(free)
    if (length(cand) == 0) break
    best <- cand[which.max(nn[cand])]
    if (nn[best] < 1e-9) break
    res <- rbind(res, data.frame(nn_distance = nn[best], position = best - 1L))
    free[max(1, best - w + 1):min(n, best + w - 1)] <- FALSE
  }
  res
}
