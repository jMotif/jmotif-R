#include <jmotif.h>

#include <limits>
#include <chrono>
#include <ctime>
#include <vector>
#include <random>
#include <algorithm> // std::stable_sort, std::max
#include <unordered_map>


class rule_interval {
public:
  int rule_id;
  int start;
  int end;
  double cover;
};

struct sort_intervals {
  bool operator()(const rule_interval &left, const rule_interval &right) {
    return (left.cover < right.cover);
  }
};

// Per-point normalized Euclidean distance between two subsequences.
//
// Both subsequences are Z-NORMALIZED before the distance is taken, so the
// comparison is of shape, not amplitude/offset -- matching the HOT-SAX and
// brute-force discord routines (hot-sax.cpp / discord.cpp both _znorm their
// windows) and the canonical jMotif GrammarViz RRA. When the spans differ in
// length, the longer is first PAA-reduced (_paa2) to the shorter length. The
// result is euclidean(znorm(a), znorm(b)) / count, divided by the number of
// compared points so spans of different lengths stay comparable.
namespace {

double slice_mean(const std::vector<double>& ts, int start, int end) {
  double sum = 0.0;
  for (int i = start; i < end; i++) {
    sum += ts[i];
  }
  return sum / (end - start);
}

double slice_stdev_pop(const std::vector<double>& ts, int start, int end, double mean) {
  return _stdev_pop(ts.data() + start, end - start, mean);
}

double vec_mean(const std::vector<double>& v) {
  double sum = 0.0;
  for (double x : v) {
    sum += x;
  }
  return sum / v.size();
}

double vec_stdev_pop(const std::vector<double>& v, double mean) {
  return _stdev_pop(v.data(), v.size(), mean);
}

double znormed_rms_dist_equal(
    const std::vector<double>& ts, int s1, int e1, int s2, int e2,
    double n_threshold) {
  int n = e1 - s1;
  double m1 = slice_mean(ts, s1, e1);
  double m2 = slice_mean(ts, s2, e2);
  double sd1 = slice_stdev_pop(ts, s1, e1, m1);
  double sd2 = slice_stdev_pop(ts, s2, e2, m2);
  bool zero1 = !(sd1 >= n_threshold);
  bool zero2 = !(sd2 >= n_threshold);

  double res = 0.0;
  for (int i = 0; i < n; i++) {
    double a = zero1 ? 0.0 : (ts[s1 + i] - m1) / sd1;
    double b = zero2 ? 0.0 : (ts[s2 + i] - m2) / sd2;
    double d = a - b;
    // Product in its own statement, so clang does not fuse it into an FMA (see jmotif.h).
    double sq = d * d;
    res += sq;
  }
  return std::sqrt(res) / n;
}

double znormed_rms_dist_slice_vec(
    const std::vector<double>& ts, int s1, int e1,
    const std::vector<double>& b, double n_threshold) {
  int n = e1 - s1;
  double m1 = slice_mean(ts, s1, e1);
  double m2 = vec_mean(b);
  double sd1 = slice_stdev_pop(ts, s1, e1, m1);
  double sd2 = vec_stdev_pop(b, m2);
  bool zero1 = !(sd1 >= n_threshold);
  bool zero2 = !(sd2 >= n_threshold);

  double res = 0.0;
  for (int i = 0; i < n; i++) {
    double a = zero1 ? 0.0 : (ts[s1 + i] - m1) / sd1;
    double bv = zero2 ? 0.0 : (b[i] - m2) / sd2;
    double d = a - bv;
    double sq = d * d;
    res += sq;
  }
  return std::sqrt(res) / n;
}

double znormed_rms_dist_vec_slice(
    const std::vector<double>& a,
    const std::vector<double>& ts, int s2, int e2,
    double n_threshold) {
  int n = a.size();
  double m1 = vec_mean(a);
  double m2 = slice_mean(ts, s2, e2);
  double sd1 = vec_stdev_pop(a, m1);
  double sd2 = slice_stdev_pop(ts, s2, e2, m2);
  bool zero1 = !(sd1 >= n_threshold);
  bool zero2 = !(sd2 >= n_threshold);

  double res = 0.0;
  for (int i = 0; i < n; i++) {
    double av = zero1 ? 0.0 : (a[i] - m1) / sd1;
    double b = zero2 ? 0.0 : (ts[s2 + i] - m2) / sd2;
    double d = av - b;
    double sq = d * d;
    res += sq;
  }
  return std::sqrt(res) / n;
}

double znormed_rms_dist_precomputed(
    const std::vector<double>& za, const std::vector<double>& zb) {
  double res = 0.0;
  int n = za.size();
  for (int i = 0; i < n; i++) {
    double d = za[i] - zb[i];
    double sq = d * d;
    res += sq;
  }
  return std::sqrt(res) / n;
}

// One span of the series compared at a given length: the span itself, or its
// PAA reduction when the length is shorter, z-normalized (all zeros when its
// standard deviation is below the threshold or NaN, as in _znorm).
struct span_key {
  int start;
  int end;
  int len;
  bool operator==(const span_key& o) const {
    return start == o.start && end == o.end && len == o.len;
  }
};

struct span_key_hash {
  std::size_t operator()(const span_key& k) const {
    std::size_t h = std::hash<int>()(k.start);
    h = h * 1000003u ^ std::hash<int>()(k.end);
    return h * 1000003u ^ std::hash<int>()(k.len);
  }
};

// The same values znormed_rms_dist_* compute on the fly, in the same order.
void span_values(const std::vector<double>& ts, int start, int end, int len,
                 double n_threshold, std::vector<double>& out) {
  out.resize(len);
  if (len == end - start) {
    double m = slice_mean(ts, start, end);
    double sd = slice_stdev_pop(ts, start, end, m);
    bool zero = !(sd >= n_threshold);
    for (int i = 0; i < len; i++) {
      out[i] = zero ? 0.0 : (ts[start + i] - m) / sd;
    }
    return;
  }
  std::vector<double> paa;
  _paa2_range(ts, start, end, len, paa);
  double m = vec_mean(paa);
  double sd = vec_stdev_pop(paa, m);
  bool zero = !(sd >= n_threshold);
  for (int i = 0; i < len; i++) {
    out[i] = zero ? 0.0 : (paa[i] - m) / sd;
  }
}

// The end (exclusive) of the series span that token t stands for, as jmotif-gi 2.2.0
// GIUtils.toTimeSeriesInterval. Under numerosity reduction token t stands for the run
// of windows indexes[t] .. indexes[t + 1] - 1, the last token for the windows up to the
// last one, so its span ends with the last window of that run. Without numerosity
// reduction the run is one window, and the span ends at indexes[t] + w_size.
int token_run_end(const std::vector<int>& indexes, int t, int ts_size, int w_size) {
  int last_window = (t + 1 < (int) indexes.size()) ? indexes[t + 1] - 1 : ts_size - w_size;
  return last_window + w_size;
}

} // namespace

// The spans of one find_discords_rra call. RRA compares the same grammar
// spans many times, and recomputing the PAA and z-normalization dominated the
// cost of a distance; each (span, length) is now computed once. The arithmetic
// is unchanged, so on x86-64 the distances are bit-identical to 1.3.2. Where
// the compiler fuses multiply-adds (Apple clang on arm64) a distance can
// differ from 1.3.2 in the last bit.
//
// The cache is bounded by a memory budget: once the next span would exceed it,
// stored spans are still reused and new ones are computed into the caller's
// scratch buffer on every call, as without a cache.
class rra_span_cache {
public:
  rra_span_cache(const std::vector<double>& ts, double n_threshold,
                 double budget_bytes)
      : ts_(ts), n_threshold_(n_threshold), budget_(budget_bytes), used_(0) {}

  const std::vector<double>& get(int start, int end, int len,
                                 std::vector<double>& scratch) {
    span_key key{start, end, len};
    auto it = spans_.find(key);
    if (it != spans_.end()) {
      return it->second;
    }
    double bytes = (double) len * sizeof(double);
    double size = bytes + ENTRY_OVERHEAD;
    if (used_ + size > budget_) {
      span_values(ts_, start, end, len, n_threshold_, scratch);
      return scratch;
    }
    used_ += size;
    std::vector<double>& out = spans_[key];
    span_values(ts_, start, end, len, n_threshold_, out);
    return out;
  }

private:
  // bytes per entry beyond the values: hash node, key, vector header
  static constexpr double ENTRY_OVERHEAD = 64.0;
  const std::vector<double>& ts_;
  double n_threshold_;
  double budget_;
  double used_;
  std::unordered_map<span_key, std::vector<double>, span_key_hash> spans_;
};

double _normalized_distance(int start1, int end1, int start2, int end2,
                            const std::vector<double>& series, double n_threshold,
                            int w_size,
                            const std::vector<std::vector<double>>* znorm_windows,
                            rra_span_cache* span_cache = nullptr) {

  int len1 = end1 - start1;
  int len2 = end2 - start2;

  if (znorm_windows != nullptr && len1 == w_size && len2 == w_size &&
      start1 >= 0 && start2 >= 0 &&
      start1 < (int)znorm_windows->size() &&
      start2 < (int)znorm_windows->size()) {
    return znormed_rms_dist_precomputed(
        znorm_windows->at(start1), znorm_windows->at(start2));
  }

  if (span_cache != nullptr) {
    static thread_local std::vector<double> scratch1, scratch2;
    int len = std::min(len1, len2);
    return znormed_rms_dist_precomputed(span_cache->get(start1, end1, len, scratch1),
                                        span_cache->get(start2, end2, len, scratch2));
  }

  static thread_local std::vector<double> paa_buf;

  if (len1 == len2) {
    return znormed_rms_dist_equal(series, start1, end1, start2, end2, n_threshold);
  }
  if (len1 < len2) {
    _paa2_range(series, start2, end2, len1, paa_buf);
    return znormed_rms_dist_slice_vec(series, start1, end1, paa_buf, n_threshold);
  }
  _paa2_range(series, start1, end1, len2, paa_buf);
  return znormed_rms_dist_vec_slice(paa_buf, series, start2, end2, n_threshold);
}

double _shrinked_distance(int start1, int end1, int start2, int end2, std::vector<double> *series){

  double res = 0;
  int count = 0;
  int len1 = end1 - start1;
  int len2 = end2 - start2;

  if(len1 == len2) {
    for(int i=0; i<len1; i++){
      double d = series->at(start1+i) - series->at(start2+i);
      double sq = d * d;
      res = res + sq;
      count++;
    }
    return sqrt(res) / (double) count;
  } else {
    int min_length = std::min(len1, len2);
    for(int i=0; i<min_length; i++){
      double d = series->at(start1+i) - series->at(start2+i);
      double sq = d * d;
      res = res + sq;
      count++;
    }
    return sqrt(res) / (double) count;
  }
}

double _mean(std::vector<int> *ts, int *start, int *end){
  int sum = 0;
  for(int i=*start; i<*end; i++){
    sum = sum + ts->at(i);
  }
  return (double) sum / (double) (*end - *start);
}

rra_discord_record find_best_rra_discord(std::vector<double> *ts, int w_size,
      std::unordered_map<int, rule_record> *grammar, std::vector<int> *indexes,
      std::vector<rule_interval> *intervals,
      std::unordered_set<int> *global_visited_positions, double n_threshold,
      const std::vector<std::vector<double>>* znorm_windows,
      const std::vector<char>* eligible,
      int seed = -1, rra_span_cache* span_cache = nullptr){

  // *****
  // std::chrono::time_point<std::chrono::system_clock> tstart0, tstart, tend;
  // tstart0 = std::chrono::system_clock::now();
  int distance_calls_counter = 0;

  // One entry per candidate interval index (not ts length — grammar intervals
  // can outnumber series points and the old ts->size() buffer overflowed here).
  std::vector<int> visit_array(intervals->size(), -1);

  //   for(auto it=intervals.begin(); it!=intervals.end(); ++it){
  //     Rcout << "R" << it->rule_id << " covr " << it->cover << std::endl;
  //   }

  // init variables
  int bestSoFarPosition = -1;
  int bestSoFarLength = -1;
  int bestSoFarRule = 0;
  double bestSoFarDistance = -1;

  // outer loop over all intervals
  for(int i = 0; i < (int) intervals->size(); i++){

    // ****
    // tstart = std::chrono::system_clock::now();

    rule_interval c_interval = intervals->at(i);

    // Rcout << c_interval.rule_id << ", " << c_interval.cover << std::endl;

    auto find = global_visited_positions->find(c_interval.start);
    if(find != global_visited_positions->end()){
      continue;
    }
    // a rule interval with no interval of its length outside its exclusion zone
    if (!(*eligible)[i]) {
      continue;
    }

    // the exclusion zone: a candidate that starts in [markStart, markEnd) overlaps the
    // interval or lies too close to it, and is not compared
    int markStart = c_interval.start - (c_interval.end - c_interval.start);
    if (markStart < 0) {
      markStart = 0;
    }
    int markEnd = c_interval.end;
    if (markEnd > (int) ts->size()) {
      markEnd = ts->size();
    }
    // the same-rule occurrences compared below, so the random phase does not compare
    // them again. Up to 1.3.3 the random phase skipped every interval that shared a
    // start with one of them, including intervals of other rules and lengths, and could
    // miss the true nearest neighbour.
    std::set<std::pair<int, int>> compared;

    // initialize the distance
    double nn_distance = std::numeric_limits<double>::max();

    // by default, we engage the random search
    bool do_random_search = true;

     //Rcout << " considering interval " << c_interval.start << "-" << c_interval.end <<
    //   " for rule " << c_interval.rule_id <<
    //    ", best so far dist " << bestSoFarDistance << std::endl;

    // Same-rule occurrences come first. They are token-index pairs mapped to
    // series positions through indexes. A zero-coverage run (rule_id -1) has
    // no other occurrence: as in GrammarViz, where each run is its own rule,
    // its only occurrence is itself, so it goes straight to the random phase,
    // which compares series intervals directly.
    std::vector<std::pair<int, int>> this_rule_occurrences;
    if (c_interval.rule_id >= 0) {
      this_rule_occurrences = grammar->at(c_interval.rule_id).rule_intervals;
    }

    for(auto it=this_rule_occurrences.begin(); it !=this_rule_occurrences.end(); ++it) {
      // Rcout << "0.0\n";
      int start = indexes->at(it->first);
      // Rcout << "0.1" << start << "\n";
      int end = token_run_end(*indexes, it->second, ts->size(), w_size);
      if ((start < markStart || start >= markEnd) && compared.emplace(start, end).second) {
        // Rcout << "    examining a candidate at " << start << "-" <<
         // end << std::endl;
        distance_calls_counter++;
        double dist = _normalized_distance(c_interval.start, c_interval.end,
                                          start, end, *ts, n_threshold,
                                          w_size, znorm_windows, span_cache);
        // keep track of best so far distance
        if (dist < nn_distance) {
          // Rcout << "    better nn distance found " << dist << std::endl;
          nn_distance = dist;
        }
        if (dist < bestSoFarDistance) {
//           Rcout << "   R " << c_interval.rule_id << ", dist " << dist <<
//            " is less than best so far, breaking off the search" << std::endl;
          do_random_search = false;
          break;
        }
      } else {
        continue;
      }
    }

    // ****
    // tend = std::chrono::system_clock::now();
    // std::chrono::duration<double> elapsed_seconds = tend - tstart;
    // std::cout << "    . pre-search part done in " << elapsed_seconds.count() << "s\n";
    // tstart = std::chrono::system_clock::now();

    if(do_random_search){
//       Rcout << " starting the random search ..." <<
//         " nn dist " << nn_distance << std::endl;
      // Rcout << "visited locations ";
      // for(auto it=visited_locations.begin(); it != visited_locations.end(); ++it){
      //  Rcout << *it << ", ";
      //}
      //Rcout << std::endl;

      // init the visit array
      int cIndex = 0;
      for (unsigned j = 0; j < intervals->size(); j++) {
        rule_interval interval = intervals->at(j);
        if ((interval.start < markStart || interval.start >= markEnd) &&
            compared.find(std::make_pair(interval.start, interval.end)) == compared.end()) {
          visit_array[cIndex] = j;
          cIndex++;
          //} else {
          // Rcout << "    - skipped " << interval.start << std::endl;
          //}
        }
      }
      cIndex--;

      // shuffle the visit array
      // only shuffle the filled portion of visit_array
      if (cIndex >= 0) {
        // seed < 0 keeps a default-constructed engine (a fixed default seed --
        // deterministic but not caller-controllable); seed >= 0 makes the phase-2
        // visit order caller-reproducible. std::mt19937 and _fisher_yates depend on no
        // implementation-defined algorithm; up to 1.3.3 std::default_random_engine
        // (minstd_rand0 in libstdc++, minstd_rand in libc++) and std::shuffle were
        // implementation-defined. Either way the discord result is
        // order-independent; only the distance-call count and search trajectory
        // depend on the order.
        std::mt19937 rng = (seed < 0) ? std::mt19937{} : std::mt19937{(unsigned) seed};
        _fisher_yates(visit_array.data(), (size_t) cIndex + 1, rng);
      }
//      for (int j = cIndex; j > 0; j--) {
//        int index = armaRand() % (j + 1);
//        int a = visit_array[index];
//        visit_array[index] = visit_array[j];
//        visit_array[j] = a;
//      }

      // while there are unvisited locations
      while (cIndex >= 0) {
        int idx = visit_array[cIndex];
        cIndex--;

        // safety check (optional)
        if (idx < 0 || idx >= (int) intervals->size()) continue;

        rule_interval randomInterval = intervals->at(idx);

        distance_calls_counter++;
        double dist = _normalized_distance(
          c_interval.start, c_interval.end,
          randomInterval.start, randomInterval.end, *ts, n_threshold,
          w_size, znorm_windows, span_cache
        );

        if (dist < bestSoFarDistance) {
          nn_distance = dist;
          break;
        }
        if (dist < nn_distance) {
          nn_distance = dist;
        }
      }

      // while there are unvisited locations
      //while (cIndex >= 0) {

        //rule_interval randomInterval = intervals->at(visit_array[cIndex]);
        //cIndex--;

        //Rcout << "    random candidate " << randomInterval.start << "-" <<
        //  randomInterval.end << ", cindex " << cIndex << std::endl;

        //distance_calls_counter++;
        //double dist = _normalized_distance(c_interval.start, c_interval.end,
        //                randomInterval.start, randomInterval.end, ts);
        //if (dist < bestSoFarDistance) {
          // Rcout << "    dist " << dist <<
          //   " is less than best so far, breaking off the search" << std::endl;
        //  nn_distance = dist;
        //  break;
        //}
        //if (dist < nn_distance) {
          // Rcout << "    better nn distance found " << dist << std::endl;
        //  nn_distance = dist;
        //}

      //}

      // ****
      // tend = std::chrono::system_clock::now();
      // std::chrono::duration<double> elapsed_seconds = tend - tstart;
      // std::cout << "    . random search done in " << elapsed_seconds.count() << "s\n";
      // tstart = std::chrono::system_clock::now();

    } // random search

    // nn_distance stays at max() when no neighbour was compared, or every
    // distance was NaN; such a candidate is not a discord (as in GrammarViz)
    if(nn_distance < std::numeric_limits<double>::max() &&
       nn_distance > bestSoFarDistance){
      bestSoFarDistance = nn_distance;
      bestSoFarPosition = c_interval.start;
      bestSoFarLength = c_interval.end - c_interval.start;
      bestSoFarRule = c_interval.rule_id;
      // Rcout << "    updating the discord " << nn_distance << " at " << bestSoFarPosition <<
       // " of length " << bestSoFarLength << " for rule " << bestSoFarRule << std::endl;
    }


  }

  // Rcout << "  RRA, distance calls: " << distance_calls_counter << std::endl;

  rra_discord_record res;
  res.rule = bestSoFarRule;
  res.start = bestSoFarPosition;
  res.end = bestSoFarPosition + bestSoFarLength;
  res.nn_distance = bestSoFarDistance;
  res.distance_calls = distance_calls_counter;

  return res;
}

// The zero-coverage candidates (rule_id -1) of a coverage curve, in series order.
std::vector<rule_interval> zero_coverage_runs(const std::vector<int>& coverage,
                                              int paa_size, int w_size) {
  std::vector<rule_interval> runs;
  int start = -1;
  bool in_interval = false;

  // Fix-1 (cross-impl port from the saxpy sibling, commit 822503b): SKIP
  // DEGENERATE zero-coverage runs shorter than a single PAA segment.
  //
  // WHAT: only emit a synthetic rule_id == -1 candidate when the uncovered
  // stretch is at least min_uncovered = max(2, paa_size) points long. A run of
  // length 1 (or any sub-paa_size span) is shorter than one PAA segment, so it
  // is not a discoverable variable-length subsequence -- there is nothing for
  // the RRA NN search to legitimately rank as a discord there. A common trigger
  // is position 0 when RePair leaves the first SAX word as a bare terminal in
  // R0, leaving a single uncovered point.
  //
  // WHY: (a) sub-PAA-segment non-discoverability (above), and (b) cross-impl
  // CONSISTENCY with the saxpy port, which already skips these (saxpy/rra.py,
  // min_uncovered = max(2, paa_size)). In saxpy the run is also numerically
  // pathological: _fast_znorm mean-centers a length-1 span to [0.0], making its
  // distance 0 to *everything*, which both fabricates a spurious nn=0 "discord"
  // and poisons the early-abandon best-so-far, inflating distance calls ~20x
  // (ECG308 100,4,4: saxpy 479,346 calls with the fix). jmotif-R 1.3.3 and
  // earlier kept a span below the threshold raw, so a length-1 span had a NONZERO
  // distance. Such a span now maps to zeros, as in jmotif-sax, and only the
  // minimum below keeps length-1 spans out.
  // On the ECG308 100,4,4 row we benchmarked the degenerate span was NOT the
  // winning discord -- but it CAN win on other rows: an A/B build comparison
  // found the C++ original (no Fix-1) reporting rule_id == -1, [0,1) (length 1)
  // as its #1 discord at ecg 100,1,2 and at a seed-99 random walk 100,4,4
  // (nonzero nn ~0.22, non-catastrophic but still a meaningless 1-point span).
  // So Fix-1 does change the result on those rows -- in the INTENDED direction,
  // removing the meaningless top "discord" and surfacing the real ones. Where it
  // was not already winning, this just removes a meaningless extra candidate; in
  // neither case is it fixing a poisoned search. The perf delta is therefore
  // expected to be modest (possibly neutral on rows with no short run) and is to
  // be MEASURED, not assumed.
  //
  // Java GrammarViz applies the same minimum: RRAIntervalBuilder drops zero runs
  // shorter than GrammarVizAnomaly.minUncoveredGapLength(paaSize) =
  // max(2, paaSize). (Older GrammarViz versions kept every run, including
  // length 1.)
  //
  // Signedness: the loop counter i is unsigned and start is int, so compute the
  // run length as a signed int (run_len = (int)i - start) before comparing, to
  // avoid an unsigned-promotion comparison.
  int min_uncovered = std::max(2, paa_size);
  // A stretch that touches a series end (starts at 0 or reaches the last point) must
  // also be at least a window long. A short uncovered end stretch, compared with longer
  // spans resampled to its length, looks far from everything and can rank as the top discord.
  int min_uncovered_end = std::max(min_uncovered, w_size);

  for (unsigned i = 0; i < coverage.size(); i++) {
    if (0 == coverage[i] && !in_interval) {
      start = i;
      in_interval = true;
    }
    if (coverage[i] > 0 && in_interval) {

      int run_len = (int) i - start;
      if (run_len >= (start == 0 ? min_uncovered_end : min_uncovered)) {

        rule_interval ri;
        // Zero-coverage stretch: no grammar rule covers it. cover = 0 makes these
        // sort FIRST (rarest-first) -- an uncovered span is maximally anomalous.
        // This matches the authoritative Java GrammarViz exactly: getZeroIntervals
        // builds them as `new RuleInterval(id, start, i, 0)` (coverage == 0,
        // GrammarVizAnomaly.java:933). NOTE this INTENTIONALLY diverges from the
        // saxpy port and from this file's previous post-pass, which both ranked
        // zero spans by their OWN occurrence count (len(zero_rule.intervals));
        // cover = 0 pushes them ahead of every count>=1 rule instead.
        ri.cover = 0;
        ri.start = start;
        ri.end=i;
        ri.rule_id=-1;

        // NOTE: this interval was previously push_back'd TWICE, duplicating every
        // zero-coverage candidate in the search list -- inflating the candidate
        // set and wasting distance calls on an identical interval. Insert once.
        runs.push_back(ri);

        // Rcout << " zero coverage from " << start << " to " << i << std::endl;
      }

      // The run always closes when coverage turns positive, whether or not it
      // qualified above -- mirrors saxpy, where `in_interval = False` sits
      // OUTSIDE the `if i - start >= min_uncovered:` length guard.
      in_interval = false;
    }
  }

  // a run that reaches the end of the series is a candidate too
  // (GrammarVizAnomaly.getZeroIntervals emits [start, length))
  if (in_interval && (int) coverage.size() - start >= min_uncovered_end) {
    rule_interval ri;
    ri.cover = 0;
    ri.start = start;
    ri.end = coverage.size();
    ri.rule_id = -1;
    runs.push_back(ri);
  }
  return runs;
}

// Internal, for tests/testthat/test_rra_run_end.R: the span ends find_discords_rra
// gives each token, for given 0-based ascending token positions. The input is trusted
// (test-only), so it is not checked.
// [[Rcpp::export(".rra_run_ends")]]
IntegerVector rra_run_ends(std::vector<int> indexes, int ts_size, int w_size) {
  IntegerVector ends(indexes.size());
  for (int t = 0; t < (int) indexes.size(); t++) {
    ends[t] = token_run_end(indexes, t, ts_size, w_size);
  }
  return ends;
}

// Internal, for tests/testthat/test_rra_run_end.R: the zero-coverage candidates
// find_discords_rra takes from a given coverage curve. The input is trusted (test-only),
// so it is not checked.
// [[Rcpp::export(".rra_zero_runs")]]
Rcpp::DataFrame rra_zero_runs(std::vector<int> coverage, int paa_size, int w_size) {
  std::vector<rule_interval> runs = zero_coverage_runs(coverage, paa_size, w_size);
  IntegerVector start(runs.size()), end(runs.size());
  for (size_t i = 0; i < runs.size(); i++) {
    start[i] = runs[i].start;
    end[i] = runs[i].end;
  }
  return Rcpp::DataFrame::create(Named("start") = start, Named("end") = end);
}

//' Finds a discord with RRA (Rare Rule Anomaly) algorithm.
//' Usually works the best with higher than that for HOT-SAX sizes of discretization parameters
//' (i.e., PAA and Alphabet sizes).
//'
//' The candidates are the intervals of the grammar rules and the runs of at least
//' \code{max(2, paa_size)} points that no rule covers (\code{rule_id} -1); a run that
//' starts at the first point or reaches the last one must also be at least
//' \code{w_size} points long. A rule interval starts at its first word's window and
//' ends with the last window its last word stands for: under "exact" and "mindist"
//' numerosity reduction a word stands for the windows from its own up to the one before
//' the next word's, and an interval that ends with the series' last word reaches the end
//' of the series. The exclusion zone of a candidate from \code{start}
//' to \code{end} (\code{end} not included) is \code{[start - (end - start), end)}; its
//' nearest neighbor is the closest interval, of any length, that starts outside that
//' zone, with the longer of the two resampled to the shorter length. A rule interval is
//' eligible, and can be reported, only if an interval of its own length starts outside
//' its zone; without one its distance would come from resampling alone. An uncovered run
//' is always eligible. Every interval remains a neighbor of the others, eligible or not.
//' After a discord is reported, no candidate that starts in its zone is reported.
//'
//' @param series the input timeseries.
//' An infinite value is an error; \code{NaN} and \code{NA} are imputed first; see
//' \code{\link{interpolate_nan}}.
//' @param w_size the sliding window size.
//' @param paa_size the PAA size.
//' @param a_size the alphabet size.
//' @param nr_strategy the numerosity reduction strategy: "none", "exact" or "mindist", in
//' lower case. Any other value is an error.
//' @param n_threshold the z-normalization threshold, a finite number > 0; see
//' \code{\link{znorm}}. 0, a negative value, \code{Inf}, \code{NaN} or \code{NA} is an
//' error.
//' @param discords_num the number of discords to report. The search returns fewer when
//' it reaches a discord whose nearest-neighbor distance is below 1e-9: such a pattern
//' repeats up to floating-point round-off and is no anomaly, so it and every later
//' discord are left out. jmotif-sax 2.1.0 (Java) and saxpy 2.2.0 use the same tolerance. When no
//' discord is found, because no candidate is eligible or none is at 1e-9 or more from its
//' neighbor, the result is an empty data frame and a warning says so.
//' @param seed the random seed for the phase-2 search-order shuffle. The default
//' (a negative value) uses the engine's fixed default seed, which is deterministic
//' but not caller-controllable; a non-negative value lets the caller choose the
//' shuffle, so a different reproducible search trajectory (and distance-call count)
//' can be obtained. The order is a Fisher-Yates shuffle over the raw output of
//' \code{std::mt19937}, whose values the C++ standard fixes, and equally frequent
//' candidates go in ascending rule id; neither uses \code{std::shuffle} or hash-table
//' iteration, which differ between C++ libraries. The reported discords are
//' identical either way -- only the search trajectory depends on it.
//' @param span_cache_mb the memory budget, in MiB, for caching z-normalized
//' grammar spans during the search (default 256). RRA compares the same spans
//' many times; caching them makes the search 1.5--3.4x faster on the test series
//' at a cost of memory (about 2 KiB per series point, e.g. 64 MiB at
//' n = 35,040). The budget is a ceiling, not an allocation: the cache grows only
//' to what the search needs. When it is full, stored spans are still reused and
//' new ones are computed on every call. \code{0} disables the cache and
//' \code{Inf} removes the cap. The results are identical for every setting.
//' @param grammar the grammar whose rules give the candidates: "repair" (the default) or
//' "sequitur", one string in lower case. Any other value is an error. "sequitur" is
//' GrammarViz's default and gives GrammarViz's discords for the same settings;
//' \code{rule_id} is then a rule of \code{\link{str_to_sequitur_grammar}}.
//' @useDynLib jmotif
//' @export
//' @references Senin Pavel and Malinchik Sergey,
//' SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model.,
//' Data Mining (ICDM), 2013 IEEE 13th International Conference on.
//' @examples
//' discords = find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 1)
//' plot(ecg0606, type = "l", col = "cornflowerblue", main = "ECG 0606")
//' lines(x=c(discords[1,2]:(discords[1,2]+100)),
//'    y=ecg0606[discords[1,2]:(discords[1,2]+100)], col="red")
// [[Rcpp::export]]
Rcpp::DataFrame find_discords_rra(NumericVector series, int w_size, int paa_size,
  int a_size, CharacterVector nr_strategy, double n_threshold = 0.01,
  int discords_num = 3, int seed = -1, double span_cache_mb = 256,
  grammar_arg grammar = "repair"){

  if (!(span_cache_mb >= 0)) {
    stop("'span_cache_mb' must be >= 0 (use Inf for no cap)");
  }
  _check_window_sax(series.length(), w_size, paa_size, a_size);
  _check_discords_num(discords_num);
  _check_threshold(n_threshold, "n_threshold");
  _check_nr_strategy(nr_strategy);

  // *****
  // std::chrono::time_point<std::chrono::system_clock> tstart0, tstart, tend;
  // tstart0 = std::chrono::system_clock::now();
  // tstart = std::chrono::system_clock::now();

  std::vector<double> ts = _interpolate_nan(Rcpp::as<std::vector<double>>(series), "'series'");
  // last: _interpolate_nan above stops on a bad series
  _check_grammar(grammar.value);
  std::vector<int> visit_array(ts.size(), -1);

  std::unordered_map<int, std::string> sax_map = _sax_via_window(
    ts, w_size, paa_size, a_size, Rcpp::as<std::string>(nr_strategy), n_threshold);

  // ****
  // tend = std::chrono::system_clock::now();
  // std::chrono::duration<double> elapsed_seconds = tend - tstart;
  // Rcout << "  sax conversion: " << elapsed_seconds.count() << "s\n";
  // tstart = std::chrono::system_clock::now();

  // not reached (the window fits the series and NaN are imputed), but an empty map
  // would make sax_str empty below
  if (sax_map.empty()) {
    return Rcpp::DataFrame::create(
      Named("rule_id") = IntegerVector(0), Named("start") = IntegerVector(0),
      Named("end") = IntegerVector(0), Named("length") = IntegerVector(0),
      Named("nn_distance") = NumericVector(0),
      Named("distance_calls") = IntegerVector(0));
  }

  // sax_map maps time-series positions to corresponding SAX words
  // to compose the string we need to order keys
  //
  std::vector<int> indexes(sax_map.size());
  int i=0;
  for(auto it = sax_map.begin(); it != sax_map.end(); ++it) {
    indexes[i] = it->first;
    i++;
  }
  sort( indexes.begin(), indexes.end() );

  // Rcout << "  there are " << indexes.size() << " SAX words..." << std::endl;

  // now compose the string
  //
  std::string sax_str;
  for(unsigned i=0; i<indexes.size(); i++){
    sax_str.append(sax_map[ indexes[i] ]).append(" ");
  }
  sax_str.erase( sax_str.end()-1 );

  // ****
  // tend = std::chrono::system_clock::now();
  // elapsed_seconds = tend - tstart;
  // Rcout << "  sax string composition: " << elapsed_seconds.count() << "s\n";

  // grammar
  //
  // *****
  // tstart = std::chrono::system_clock::now();
  const bool sequitur = Rcpp::as<std::string>(grammar.value) == "sequitur";
  std::unordered_map<int, rule_record> grammar_rules =
    sequitur ? _str_to_sequitur_grammar(sax_str) : _str_to_repair_grammar(sax_str);

  // ****
  // tend = std::chrono::system_clock::now();
  // elapsed_seconds = tend - tstart;
  // Rcout << "  grammar inferred in: " << elapsed_seconds.count() << "s\n";
  // Rcout << "  there are " << grammar.size() << " RePair rules including R0..." << std::endl;

  // *****
  // tstart = std::chrono::system_clock::now();

  // making intervals and ranking by the rule use
  // meanwhile build the coverage curve
  //
  std::vector<rule_interval> intervals;
  std::vector<int> coverage_array(ts.size(), 0);
  // rules in ascending id, as Java GrammarViz iterates them: grammar_rules is a
  // std::unordered_map, whose iteration order differs between standard libraries and
  // used to set the order of equally frequent candidates (and of exactly tied discords)
  std::vector<int> grammar_ids;
  grammar_ids.reserve(grammar_rules.size());
  for (const auto& kv : grammar_rules) {
    grammar_ids.push_back(kv.first);
  }
  std::sort(grammar_ids.begin(), grammar_ids.end());
  for (int grammar_id : grammar_ids) {
    auto it = grammar_rules.find(grammar_id);
    if(0 == it->first){
      continue; // skip R0
    }
    for(auto rit = it->second.rule_intervals.begin(); rit != it->second.rule_intervals.end(); ++rit) {
      int t_start = rit->first;
      int t_end = rit->second;
      // start and end here is for the string tokens, not for time series points
      //
      int start = indexes[t_start];
      int end = token_run_end(indexes, t_end, ts.size(), w_size);
      // Rcout << start << "_" << end << std::endl;
      // Rcout << " * rule interval " << start << " " << end << std::endl;
      for(int i=start; i<end; ++i){ // rule coverage
        coverage_array[i] = coverage_array[i] + 1;
      }
      rule_interval rr;
      rr.rule_id = it->first;
      rr.start = start;
      rr.end = end;
      // Sort key set at construction (mirrors GrammarViz Java
      // RuleInterval.setCoverage(rule.getRuleIntervals().size()),
      // GrammarVizAnomaly.java:740): RULE FREQUENCY -- the number of
      // occurrences of this interval's grammar rule, NOT per-point coverage.
      // A rule seen once is, by construction, the most anomalous pattern.
      rr.cover = (double) it->second.rule_intervals.size();
      intervals.push_back(rr);
    }
  }

  std::vector<rule_interval> zero_runs = zero_coverage_runs(coverage_array, paa_size, w_size);
  intervals.insert(intervals.end(), zero_runs.begin(), zero_runs.end());

  // Rank the candidate intervals "rarest first" so the early-abandoning NN
  // search builds a strong best-so-far distance quickly.
  //
  // Sort key: RULE FREQUENCY -- the number of occurrences of the interval's
  // grammar rule (a rule seen once is, by construction, the most anomalous
  // pattern). This matches the canonical jMotif GrammarViz (Java) RRA and the
  // saxpy port. We reuse the `cover` field (and the existing sort_intervals
  // comparator, left.cover < right.cover) to carry the frequency, so a small
  // count sorts first. The frequency is now set on each interval at
  // construction time (see the build loop above and zero_coverage_runs),
  // so no separate pass is needed here -- the comparator just reads the
  // pre-set field, exactly as the Java reference does
  // (RRAImplementation.findBestDiscordForIntervals sorts on getCoverage()).
  //
  // NOTE -- alternative ordering: MEAN PER-POINT COVERAGE (how many rules
  // overlap each point of the span), jmotif-R's historical key. It is a local
  // density measure rather than a pattern-rarity one, and the two are nearly
  // uncorrelated. To use coverage instead, set cover from the coverage curve
  // with a pass like:
  //     for(auto it=intervals.begin(); it!=intervals.end(); ++it)
  //         it->cover = _mean(&coverage_array, &it->start, &it->end);
  //
  // Tie handling: the key is a small INTEGER frequency, so large tie-groups
  // form (all freq-1 rules, all freq-2 rules, ...). We use std::STABLE_sort to
  // match the two reference impls -- Java's Collections.sort (stable TimSort,
  // single Double.compare key, NO secondary key) and saxpy's list.sort (also
  // stable). stable_sort preserves construction order within a tie-group and
  // removes the run-to-run / STL-version reordering that the previous std::sort
  // could introduce. The construction order is ascending rule id (see above), as
  // in Java, then the zero-coverage runs in series order. We deliberately keep the single
  // frequency key with no secondary tie-break, mirroring all three sibling
  // implementations rather than inventing one here.

  // sort the intervals rare < frequent (stable: preserve construction order on ties)
  std::stable_sort(intervals.begin(), intervals.end(), sort_intervals());


  // ******
  // tend = std::chrono::system_clock::now();
  // elapsed_seconds = tend - tstart;
  // Rcout << "  there are " << intervals.size() <<" rule intervals inferred in "
  //       << elapsed_seconds.count() << std::endl;
  // Rcout << "  top coverage for interval of rule " << intervals[0].rule_id << " starting at "
  //       << intervals[0].start << " ending at " << intervals[0].end << " : " << intervals[0].cover
  //       << std::endl;
  // int last_idx = intervals.size() - 1;
  // Rcout << "  bottom coverage for interval of rule " << intervals[last_idx].rule_id
  //       << " starting at " << intervals[last_idx].start << " ending at " << intervals[last_idx].end
  //       << " : " << intervals[last_idx].cover << std::endl;
  // tstart = std::chrono::system_clock::now();

  // A rule interval is a candidate only if some interval of the same length starts
  // outside its exclusion zone [start - length, end). Otherwise its nearest neighbour is
  // a shorter or longer interval resampled to its length: on a periodic series the
  // longest rule interval, whose zone leaves no interval of its length, was reported as
  // a discord at a distance PAA had made up (sin(2 * pi * (0:599) / 50), w 50: 203-452
  // at 0.1418). Zero-coverage runs (rule_id -1) stay candidates; such a run rarely has
  // a twin of its length. It remains a neighbour of the other candidates either way.
  std::vector<char> eligible(intervals.size(), 1);
  {
    // per length, the smallest and largest start
    std::unordered_map<int, std::pair<int, int>> start_range;
    for (const rule_interval& iv : intervals) {
      int len = iv.end - iv.start;
      auto it = start_range.find(len);
      if (it == start_range.end()) {
        start_range.emplace(len, std::make_pair(iv.start, iv.start));
      } else {
        it->second.first = std::min(it->second.first, iv.start);
        it->second.second = std::max(it->second.second, iv.start);
      }
    }
    for (unsigned i = 0; i < intervals.size(); i++) {
      const rule_interval& iv = intervals[i];
      if (iv.rule_id < 0) {
        continue;
      }
      int len = iv.end - iv.start;
      int zone_start = std::max(0, iv.start - len);
      const std::pair<int, int>& r = start_range.at(len);
      eligible[i] = (r.first < zone_start || r.second >= iv.end) ? 1 : 0;
    }
  }

  // from here on we'll be calling find best discord...
  std::unordered_set<int> global_visited_positions;
  // global_visited_positions.reserve(ts.size());

  int n_windows = (int)ts.size() - w_size + 1;
  std::vector<std::vector<double>> znorm_windows(n_windows);
  for (int wi = 0; wi < n_windows; wi++) {
    _znorm_slice(ts, wi, wi + w_size, n_threshold, znorm_windows[wi]);
  }

  // z-normalized spans, shared by every discord of this search
  // A zero budget stores nothing but still computes spans through the cache's
  // code (span_values into scratch), so every budget runs the same arithmetic
  // and gives identical results on any compiler. (On macOS arm64 the older
  // on-the-fly path differed from the cached one in the last bit: clang keeps
  // its per-element branching loop scalar and fuses every d * d + res into an
  // fmadd, one rounding per term, while the cached loop vectorizes into fmul
  // plus in-order fadd, two roundings per term as on x86-64.)
  rra_span_cache span_cache(ts, n_threshold, span_cache_mb * 1024.0 * 1024.0);
  rra_span_cache* span_cache_ptr = &span_cache;

  std::vector<rra_discord_record> discords;

  while((int) discords.size() < discords_num){

    // tstart = std::chrono::system_clock::now();

    rra_discord_record d = find_best_rra_discord(&ts, w_size, &grammar_rules,
                              &indexes, &intervals, &global_visited_positions, n_threshold,
                              &znorm_windows, &eligible, seed, span_cache_ptr);
    // Rcout << d.nn_distance;

    // no candidate left (-1), or the best one has a copy elsewhere up to round-off
    // (DISCORD_TOLERANCE): stop, as GrammarViz's RRAValidation.isValidDiscord does
    if(!(d.nn_distance >= DISCORD_TOLERANCE)){
      break;
    }
    discords.push_back(d);

    // mark the location
    int markStart = d.start - (d.end - d.start);
    if (markStart < 0) {
      markStart = 0;
    }
    int markEnd = d.end;
    if (markEnd > (int) ts.size()) {
      markEnd = ts.size();
    }
    for(int j=markStart;j<markEnd;j++){
      global_visited_positions.emplace(j);
    }

    // *****
    // tend = std::chrono::system_clock::now();
    // elapsed_seconds = tend - tstart;
    // Rcout << "  search for discord " << discords.size() - 1 <<" finished in "
    //       << elapsed_seconds.count() << std::endl;
  }

//   tend = std::chrono::system_clock::now();
//   elapsed_seconds = tend - tstart;
//   std::cout << "discord found in: " << elapsed_seconds.count() << "s\n";

  if (discords.empty()) {
    // no candidate is eligible (see above), or none is at 1e-9 or more from its neighbour
    Rcpp::warning("find_discords_rra() found no discord: no candidate is eligible, or none "
                  "has a distance of at least 1e-9 to a neighbour outside its exclusion band");
  }

  // make results
  std::vector<int> rule_ids;
  std::vector<int> starts;
  std::vector<int> ends;
  std::vector<int> lengths;
  std::vector<double > nn_distances;
  std::vector<int> distance_calls;


  for(auto it = discords.begin(); it != discords.end(); it++) {
    rule_ids.push_back(it->rule);
    starts.push_back(it->start);
    ends.push_back(it->end);
    lengths.push_back(it->end - it->start);
    nn_distances.push_back(it->nn_distance);
    distance_calls.push_back(it->distance_calls);
  }

  // make results
  return Rcpp::DataFrame::create(
    Named("rule_id") = rule_ids,
    Named("start") = starts,
    Named("end") = ends,
    Named("length") = lengths,
    Named("nn_distance") = nn_distances,
    Named("distance_calls") = distance_calls
  );

}
