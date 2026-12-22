#include <jmotif.h>

// this finds the best discord given a time series, sliding window size, and a
// "registry" of the position which are to be tested
static discord_record find_best_discord_brute_force(const NumericVector& series, int w_size,
                                                    std::vector<std::vector<double>>* znorms,
                                                    VisitRegistry* globalRegistry, int seed) {

  double best_so_far_distance = -1.0;
  int best_so_far_index = -1;
  unsigned int dist_calls = 0;

  // one slot per window start 0..size-w_size, the last window included (matches saxpy)
  VisitRegistry outerRegistry(series.size() - w_size + 1, seed);
  int outer_idx = outerRegistry.getNextUnvisited();

  while(!(-1==outer_idx)){ // while there is a position to try

    outerRegistry.markVisited(outer_idx);
    if(globalRegistry->isVisited(outer_idx)){
      outer_idx = outerRegistry.getNextUnvisited();
      continue; // break the loop
    }

    // distance is measured between z-NORMED windows (shape similarity), matching
    // HOT-SAX and the saxpy / Java implementations; znorms are precomputed.
    std::vector<double>* candidate_seq = &(znorms->at(outer_idx));

    double nnDistance = std::numeric_limits<double>::max();
    VisitRegistry innerRegistry(series.size() - w_size + 1, seed);

    int inner_idx = innerRegistry.getNextUnvisited();
    while(!(-1==inner_idx)){
      innerRegistry.markVisited(inner_idx);
      // non-overlap: |i - j| >= w_size (>= matches saxpy)
      if(std::abs(inner_idx - outer_idx) >= w_size) {
        std::vector<double>* curr_seq = &(znorms->at(inner_idx));
        double dist = _early_abandoned_dist(candidate_seq, curr_seq, nnDistance);
        dist_calls = dist_calls + 1;
        if ( (!std::isnan(dist)) && dist < nnDistance) {
          nnDistance = dist;
        }
      }
      inner_idx = innerRegistry.getNextUnvisited();
    }

    // strictly larger NN distance, or exact tie with a smaller index
    // (deterministic lowest-index tie-break, matching saxpy)
    if (nnDistance != std::numeric_limits<double>::max()
          && (nnDistance > best_so_far_distance
              || (nnDistance == best_so_far_distance && outer_idx < best_so_far_index))) {
      best_so_far_distance = nnDistance;
      best_so_far_index = outer_idx;
    }

    outer_idx = outerRegistry.getNextUnvisited();
  }

  struct discord_record res;
  res.index = best_so_far_index;
  res.nn_distance = best_so_far_distance;
  res.dist_calls = dist_calls;
  return res;
}


//' Finds a discord using brute force algorithm.
//'
//' @param ts the input timeseries.
//' An infinite value is an error; \code{NaN} and \code{NA} are imputed first; see
//' \code{\link{interpolate_nan}}.
//' @param w_size the sliding window size.
//' @param discords_num the number of discords to report. The search returns fewer when
//' it reaches a discord whose nearest-neighbor distance is below 1e-9: such a pattern
//' repeats up to floating-point round-off and is no anomaly, so it and every later
//' discord are left out. jmotif-sax 2.1.0 (Java) and saxpy 2.2.0 use the same tolerance. When no
//' discord is left, the result is an empty data frame and a warning says so.
//' @param n_threshold the z-normalization threshold, a finite number > 0; see
//' \code{\link{znorm}}. 0, a negative value, \code{Inf}, \code{NaN} or \code{NA} is an
//' error.
//' @param seed the random seed for the candidate visit order; a negative value
//' (the default) leaves it non-reproducible, a non-negative value makes the
//' search trajectory (and its distance-call count) reproducible. The order is a Fisher-Yates shuffle over
//' the raw output of \code{std::mt19937}, whose values the C++ standard fixes; it does not
//' use \code{std::shuffle} or hash-table iteration, which differ between C++ libraries.
//' The reported discords are identical either way.
//' @useDynLib jmotif
//' @export
//' @references Keogh, E., Lin, J., Fu, A.,
//' HOT SAX: Efficiently finding the most unusual time series subsequence.
//' Proceeding ICDM '05 Proceedings of the Fifth IEEE International Conference on Data Mining
//' @examples
//' discords = find_discords_brute_force(ecg0606[1:600], 100, 1)
//' plot(ecg0606[1:600], type = "l", col = "cornflowerblue", main = "ECG 0606")
//' lines(x=c(discords[1,2]:(discords[1,2]+100)),
//'    y=ecg0606[discords[1,2]:(discords[1,2]+100)], col="red")
// [[Rcpp::export]]
Rcpp::DataFrame find_discords_brute_force(
    NumericVector ts, int w_size, int discords_num, double n_threshold = 0.01,
    int seed = -1) {

  _check_window(ts.length(), w_size);
  _check_discords_num(discords_num);
  _check_threshold(n_threshold, "n_threshold");

  std::vector<int> positions;
  std::vector<unsigned int> distance_calls;
  std::vector<double > distances;

  // Precompute z-normed windows once (distance is on z-normed shape).
  std::vector<double> series = _interpolate_nan(Rcpp::as< std::vector<double> >(ts), "'ts'");
  int n_windows = series.size() - w_size + 1;
  std::vector<std::vector<double>> znorms(n_windows);
  for(int i = 0; i < n_windows; i++){
    std::vector<double> sub(series.begin() + i, series.begin() + i + w_size);
    znorms[i] = _znorm(sub, n_threshold);
  }

  VisitRegistry registry(ts.length(), seed);
  // positions past the last window start are never candidates; the last window is
  registry.markVisited(ts.length() - w_size + 1, ts.length());

  int discord_counter = 0;
  while(discord_counter < discords_num){

    discord_record rec = find_best_discord_brute_force(ts, w_size, &znorms, &registry, seed);

    // no candidate left, or the best one repeats up to round-off (DISCORD_TOLERANCE)
    if(rec.index == -1 || rec.nn_distance < DISCORD_TOLERANCE){ break; }

    positions.push_back(rec.index);
    distances.push_back(rec.nn_distance);
    distance_calls.push_back(rec.dist_calls);

    // exclusion zone +/-(w_size-1) (markVisited end exclusive, positions below 0
    // skipped), matching saxpy
    int start = rec.index - w_size + 1;
    int end = rec.index + w_size;

    registry.markVisited(start, end);
    discord_counter = discord_counter + 1;
  }

  // the warning find_discords_rra() gives, word for word
  if (positions.empty()) {
    Rcpp::warning("find_discords_brute_force() found no discord: no candidate has a "
                  "distance of at least 1e-9 to a neighbour outside its exclusion band");
  }

  // make results
  return Rcpp::DataFrame::create(
    Named("nn_distance") = distances,
    Named("position") = positions,
    Named("distance_calls") = distance_calls
  );
}
