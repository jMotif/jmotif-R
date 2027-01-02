#include <jmotif.h>
//

// the windows come z-normalized in znorms, so no threshold is needed here
static discord_record find_best_discord_hotsax(std::vector<double>* ts, int w_size,
          std::vector<std::vector<double>>* znorms,
          std::unordered_map<std::string, std::vector<int>>* word2indexes,
          std::multimap<int, std::string>* ordered_words, VisitRegistry* globalRegistry,
          int seed) {

  unsigned int distance_calls = 0;

  double best_so_far_distance = 0;
  int best_so_far_index = -1;

  // One visit order for the whole search: one slot per window start 0..size-w_size, the last
  // window included (matches saxpy). A candidate that reaches the random search walks it
  // from the back.
  const std::vector<int> order = VisitRegistry(ts->size() - w_size + 1, seed).indexes;
  std::vector<char> same_word(order.size(), 0);

  // outer heuristics with the magic array
  for(std::multimap<int, std::string>::iterator it = ordered_words->begin();
      it != ordered_words->end(); ++it) {

    const std::vector<int>& word_occurrences = word2indexes->at(it->second);
    // the random search of a candidate skips the windows of its own word
    for(unsigned i=0; i<word_occurrences.size(); i++){
      same_word[word_occurrences[i]] = 1;
    }
    for(unsigned i=0; i<word_occurrences.size(); i++){

      int candidate_idx = word_occurrences[i];
      if(globalRegistry->isVisited(candidate_idx)){
        continue;
      }

      // z-normed windows are precomputed once (same approach as brute-force).
      std::vector<double>* candidate_seq = &(znorms->at(candidate_idx));

      bool doRandomSearch = true;
      double nnDistance = std::numeric_limits<double>::max();

      // short loop over the similar sequencing finding the best distance
      for(unsigned j=0; j<word_occurrences.size(); j++){

        int inner_idx = word_occurrences[j];

        // exclude overlapping subsequences: |i - j| >= w_size (non-overlap),
        // i.e. skip when the gap is < w_size. (>= matches saxpy.)
        if( std::abs(inner_idx-candidate_idx) >= w_size){

          std::vector<double>* curr_seq = &(znorms->at(inner_idx));

          // early-abandoned at the running NN distance (NaN once it exceeds it)
          double dist = _early_abandoned_dist(candidate_seq, curr_seq, nnDistance);
          distance_calls++;

          if(!std::isnan(dist) && dist < nnDistance){
            nnDistance = dist;
          }
          if(!std::isnan(dist) && dist < best_so_far_distance){
            doRandomSearch = false;
            break;
          }
        }
      }

      if(doRandomSearch){
        for(size_t k=order.size(); k>0; k--){
          int inner_idx = order[k-1];
          if(!same_word[inner_idx] && std::abs(inner_idx-candidate_idx) >= w_size){

            std::vector<double>* curr_seq = &(znorms->at(inner_idx));

            double dist = _early_abandoned_dist(candidate_seq, curr_seq, nnDistance);
            distance_calls++;

            if(!std::isnan(dist) && dist < nnDistance){
              nnDistance = dist;
            }
            if(!std::isnan(dist) && dist < best_so_far_distance){
              break;
            }
          }
        }
      }

      // Update on a strictly larger NN distance, or on an exact tie with a
      // smaller index -- a deterministic lowest-index tie-break so the result
      // is independent of the (RNG-driven) visit order (matches saxpy).
      if(nnDistance < std::numeric_limits<double>::max() &&
         (nnDistance > best_so_far_distance ||
          (nnDistance == best_so_far_distance && candidate_idx < best_so_far_index))){
        best_so_far_distance = nnDistance;
        best_so_far_index = candidate_idx;
      }
    }
    for(unsigned i=0; i<word_occurrences.size(); i++){
      same_word[word_occurrences[i]] = 0;
    }

  }

  struct discord_record res;
  res.index = best_so_far_index;
  res.nn_distance = best_so_far_distance;
  res.dist_calls = distance_calls;
  return res;
}

//' Finds a discord (i.e. time series anomaly) with HOT-SAX.
//' Usually works the best with lower sizes of discretization parameters: PAA and Alphabet.
//'
//' @param ts the input timeseries.
//' A factor, a matrix of other than one column or an array of three or more dimensions is
//' an error.
//' An infinite value is an error; \code{NaN} and \code{NA} are imputed first; see
//' \code{\link{interpolate_nan}}.
//' @param w_size the sliding window size.
//' @param paa_size the PAA size.
//' @param a_size the alphabet size.
//' @param n_threshold the z-normalization threshold, a finite number > 0; see
//' \code{\link{znorm}}. 0, a negative value, \code{Inf}, \code{NaN} or \code{NA} is an
//' error.
//' @param discords_num the number of discords to report. The search returns fewer when
//' it reaches a discord whose nearest-neighbor distance is below 1e-9: such a pattern
//' repeats up to floating-point round-off and is no anomaly, so it and every later
//' discord are left out. jmotif-sax 2.1.0 (Java) and saxpy 2.2.0 use the same tolerance. When no
//' discord is left, the result is an empty data frame and a warning says so.
//' @param seed the random seed for the random-search visit order; a negative
//' value (the default) leaves it non-reproducible, a non-negative value makes
//' the search trajectory (and its distance-call count) reproducible. The order is a Fisher-Yates shuffle over
//' the raw output of \code{std::mt19937}, whose values the C++ standard fixes; it does not
//' use \code{std::shuffle} or hash-table iteration, which differ between C++ libraries.
//' The reported discords are identical either way.
//' @export
//' @references Keogh, E., Lin, J., Fu, A.,
//' HOT SAX: Efficiently finding the most unusual time series subsequence.
//' Proceeding ICDM '05 Proceedings of the Fifth IEEE International Conference on Data Mining
//' @examples
//' discords = find_discords_hotsax(ecg0606, 100, 3, 3, 0.01, 1)
//' plot(ecg0606, type = "l", col = "cornflowerblue", main = "ECG 0606")
//' lines(x=c((discords[1,2]+1):(discords[1,2]+100)),
//'    y=ecg0606[(discords[1,2]+1):(discords[1,2]+100)], col="red")
// [[Rcpp::export]]
Rcpp::DataFrame find_discords_hotsax(NumericVector ts, int w_size, int paa_size,
                                      int a_size, double n_threshold, int discords_num,
                                      int seed = -1) {

  _check_series(ts, "ts");
  _check_window_sax(ts.length(), w_size, paa_size, a_size);
  _check_discords_num(discords_num);
  _check_threshold(n_threshold, "n_threshold");

  std::vector<double> series = _interpolate_nan(Rcpp::as< std::vector<double> > (ts), "'ts'");

  // first step - fill in these maps which are the direct and inverse indices
  // of sax words and their positions
  std::map<int, std::string> idx2word;
  std::unordered_map<std::string, std::vector<int> > word2indexes;

  const auto cuts = _alphabet_to_cuts(a_size);
  for (unsigned i = 0; i <= series.size() - w_size; i++) {

    std::vector<double>::const_iterator first = series.begin() + i;
    std::vector<double>::const_iterator last = series.begin() + i + w_size;
    std::vector<double> sub_section(first, last);

    sub_section = _znorm(sub_section, n_threshold);
    sub_section = _paa2(sub_section, paa_size);
    std::string curr_str = _series_to_string(sub_section, cuts);

    idx2word.insert(std::make_pair(i, curr_str));
    if (word2indexes.find(curr_str) == word2indexes.end()){
      std::vector<int> v; // since no entry has been found add the new one
      v.push_back(i);
      word2indexes.insert(std::make_pair(curr_str, v));
    }else{
      word2indexes[curr_str].push_back(i); // add the idx to an existing entry
    }
  }

  // this is a magic array map that is ordered by the words frequency
  //
  // Words of equal frequency keep the order of their first occurrence: idx2word is a
  // std::map, so this loop visits positions in order. It used to iterate word2indexes,
  // whose order depends on the standard library's hash table (libstdc++ and libc++
  // differ), and that order fed the outer loop and the distance-call count.
  std::multimap<int, std::string> ordered_words;
  for (std::map<int, std::string>::iterator it = idx2word.begin(); it != idx2word.end(); ++it) {
    const std::vector<int>& occ = word2indexes.at(it->second);
    if (occ.front() == it->first) {
      ordered_words.insert(std::make_pair((int) occ.size(), it->second));
    }
  }

  // ------------- discords finding -------------------------------------------------------
  std::vector<int> positions;
  std::vector<unsigned int> distance_calls;
  std::vector<double > distances;

  // Precompute z-normed windows once (distance is on z-normed shape), matching
  // find_discords_brute_force and avoiding repeated _znorm per comparison.
  int n_windows = series.size() - w_size + 1;
  std::vector<std::vector<double>> znorms(n_windows);
  for(int i = 0; i < n_windows; i++){
    std::vector<double> sub(series.begin() + i, series.begin() + i + w_size);
    znorms[i] = _znorm(sub, n_threshold);
  }

  VisitRegistry registry(series.size(), seed);
  // positions past the last window start are never candidates; the last window is
  registry.markVisited(series.size() - w_size + 1, series.size());

  int discord_counter = 0;
  while(discord_counter < discords_num){

    discord_record rec = find_best_discord_hotsax(&series,
                            w_size, &znorms, &word2indexes, &ordered_words, &registry, seed);

    // no candidate left, or the best one repeats up to round-off (DISCORD_TOLERANCE)
    if(rec.index == -1 || rec.nn_distance < DISCORD_TOLERANCE){ break; }

    positions.push_back(rec.index);
    distances.push_back(rec.nn_distance);
    distance_calls.push_back(rec.dist_calls);

    // exclusion zone +/-(w_size-1) around the found discord (markVisited end is
    // exclusive, positions below 0 skipped), matching saxpy.
    int start = rec.index - w_size + 1;
    int end = rec.index + w_size;
    registry.markVisited(start, end);
    discord_counter = discord_counter + 1;
  }

  // the warning find_discords_rra() gives, word for word
  if (positions.empty()) {
    Rcpp::warning("find_discords_hotsax() found no discord: no candidate has a "
                  "distance of at least 1e-9 to a neighbour outside its exclusion band");
  }

  // make results
  return Rcpp::DataFrame::create(
    Named("nn_distance") = distances,
    Named("position") = positions,
    Named("distance_calls") = distance_calls
  );

}
