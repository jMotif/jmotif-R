#include <jmotif.h>

#include <limits>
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

// The values of span_key{start, end, len}: the span, or its PAA reduction to len,
// z-normalized.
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
// cost of a distance. Caching leaves the arithmetic unchanged, so on x86-64
// the distances are bit-identical to 1.3.2. The pragma in jmotif.h disables
// contraction on Apple clang unless the user sets -ffp-contract=fast.
//
// The cache is bounded by a memory budget: once the next span would exceed it,
// stored spans are still reused and new ones are computed into the caller's
// scratch buffer on every call, as with a zero budget.
class rra_span_cache {
public:
  rra_span_cache(const std::vector<double>& ts, double n_threshold,
                 double span_cache_mb)
      : ts_(ts), n_threshold_(n_threshold), budget_(span_cache_mb * 1024.0 * 1024.0), used_(0) {}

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

// Per-point normalized Euclidean distance between two subsequences.
//
// Both subsequences are Z-NORMALIZED before the distance is taken, so the
// comparison is of shape, not amplitude/offset -- matching the HOT-SAX and
// brute-force discord routines (hot-sax.cpp / discord.cpp both _znorm their
// windows) and the canonical jMotif GrammarViz RRA. When the spans differ in
// length, the longer is first PAA-reduced (_paa2_range) to the shorter length. The
// result is euclidean(znorm(a), znorm(b)) / count, divided by the number of
// compared points so spans of different lengths stay comparable.
static double _normalized_distance(int start1, int end1, int start2, int end2,
                                   int w_size,
                                   const std::vector<std::vector<double>>* znorm_windows,
                                   rra_span_cache* span_cache) {

  int len1 = end1 - start1;
  int len2 = end2 - start2;

  // a span of w_size points starts at a window: no interval starts below 0 or ends past
  // the series
  if (len1 == w_size && len2 == w_size) {
    return znormed_rms_dist_precomputed(
        znorm_windows->at(start1), znorm_windows->at(start2));
  }

  static thread_local std::vector<double> scratch1, scratch2;
  int len = std::min(len1, len2);
  return znormed_rms_dist_precomputed(span_cache->get(start1, end1, len, scratch1),
                                      span_cache->get(start2, end2, len, scratch2));
}

static rra_discord_record find_best_rra_discord(int w_size,
      const std::unordered_map<int, rule_record>& grammar,
      std::vector<rule_interval> *intervals,
      std::unordered_set<int> *global_visited_positions,
      const std::vector<std::vector<double>>* znorm_windows,
      const std::vector<char>* eligible,
      int seed, rra_span_cache* span_cache){

  int distance_calls_counter = 0;

  // One entry per candidate interval: grammar intervals can outnumber series points.
  std::vector<int> visit_array(intervals->size(), -1);

  // init variables
  int bestSoFarPosition = -1;
  int bestSoFarLength = -1;
  int bestSoFarRule = 0;
  double bestSoFarDistance = -1;

  // outer loop over all intervals
  for(int i = 0; i < (int) intervals->size(); i++){

    rule_interval c_interval = intervals->at(i);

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
    // the same-rule occurrences compared below, so the random phase does not compare
    // them again. Up to 1.3.3 the random phase skipped every interval that shared a
    // start with one of them, including intervals of other rules and lengths, and could
    // miss the true nearest neighbour.
    std::set<std::pair<int, int>> compared;

    // initialize the distance
    double nn_distance = std::numeric_limits<double>::max();

    // by default, we engage the random search
    bool do_random_search = true;

    // Compare the other spans of this rule first. An uncovered run has no peers.
    if (c_interval.rule_id >= 0) {
      for (const auto& span : grammar.at(c_interval.rule_id).spans) {
        int start = span.first;
        int end = span.second;
        if ((start < markStart || start >= markEnd) && compared.emplace(start, end).second) {
          distance_calls_counter++;
          double dist = _normalized_distance(c_interval.start, c_interval.end,
                                            start, end,
                                            w_size, znorm_windows, span_cache);
          // keep track of best so far distance
          if (dist < nn_distance) {
            nn_distance = dist;
          }
          if (dist < bestSoFarDistance) {
            do_random_search = false;
            break;
          }
        }
      }
    }

    if(do_random_search){
      // init the visit array
      int cIndex = 0;
      for (unsigned j = 0; j < intervals->size(); j++) {
        rule_interval interval = intervals->at(j);
        if ((interval.start < markStart || interval.start >= markEnd) &&
            compared.find(std::make_pair(interval.start, interval.end)) == compared.end()) {
          visit_array[cIndex] = j;
          cIndex++;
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

      // while there are unvisited locations
      while (cIndex >= 0) {
        int idx = visit_array[cIndex];
        cIndex--;

        rule_interval randomInterval = intervals->at(idx);

        distance_calls_counter++;
        double dist = _normalized_distance(
          c_interval.start, c_interval.end,
          randomInterval.start, randomInterval.end,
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
    } // random search

    // nn_distance stays at max() when no neighbour was compared, or every
    // distance was NaN; such a candidate is not a discord (as in GrammarViz)
    if(nn_distance < std::numeric_limits<double>::max() &&
       nn_distance > bestSoFarDistance){
      bestSoFarDistance = nn_distance;
      bestSoFarPosition = c_interval.start;
      bestSoFarLength = c_interval.end - c_interval.start;
      bestSoFarRule = c_interval.rule_id;
    }


  }

  rra_discord_record res;
  res.rule = bestSoFarRule;
  res.start = bestSoFarPosition;
  res.end = bestSoFarPosition + bestSoFarLength;
  res.nn_distance = bestSoFarDistance;
  res.distance_calls = distance_calls_counter;

  return res;
}

// The zero-coverage candidates (rule_id -1) of a coverage curve, in series order.
static std::vector<rule_interval> zero_coverage_runs(const std::vector<int>& coverage,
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

// Internal, for tests/testthat/test_rra_spans.R: normalize a span directly,
// before any sliding-window normalization. Inputs are trusted.
// [[Rcpp::export(".rra_span_values")]]
std::vector<double> rra_span_values(std::vector<double> ts, int len, double n_threshold) {
  std::vector<double> out;
  span_values(ts, 0, (int) ts.size(), len, n_threshold, out);
  return out;
}

// Internal, for tests/testthat/test_rra_spans.R: which requests use the cache
// instead of scratch space, for trusted starts and a common span length.
// [[Rcpp::export(".rra_cached")]]
LogicalVector rra_cached(std::vector<double> ts, IntegerVector starts, int len,
                         double n_threshold, double span_cache_mb) {
  rra_span_cache cache(ts, n_threshold, span_cache_mb);
  std::vector<double> scratch;
  LogicalVector cached(starts.size());
  for (int i = 0; i < starts.size(); i++) {
    int start = starts[i];
    cached[i] = &cache.get(start, start + len, len, scratch) != &scratch;
  }
  return cached;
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

// Both callers check the window first so RRA can check discords_num next.
// Return the imputed series in ts for RRA's distance calculations.
static std::unordered_map<int, rule_record> series_grammar(
    NumericVector series, int w_size, int paa_size, int a_size, CharacterVector nr_strategy,
    double n_threshold, grammar_arg grammar, std::vector<double>& ts) {
  _check_threshold(n_threshold, "n_threshold");
  _check_nr_strategy(nr_strategy);
  ts = _interpolate_nan(Rcpp::as<std::vector<double>>(series), "'series'");
  _check_grammar(grammar.value);

  const auto sax = _sax_via_window(ts, w_size, paa_size, a_size,
                                  Rcpp::as<std::string>(nr_strategy), n_threshold);
  std::vector<int> indexes;
  indexes.reserve(sax.size());
  for (const auto& word : sax) {
    indexes.push_back(word.first);
  }
  std::sort(indexes.begin(), indexes.end());
  std::string words;
  for (int start : indexes) {
    words.append(sax.at(start)).append(" ");
  }
  words.pop_back();

  const bool sequitur = Rcpp::as<std::string>(grammar.value) == "sequitur";
  auto rules = sequitur ? _str_to_sequitur_grammar(words) : _str_to_repair_grammar(words);
  for (auto& entry : rules) {
    rule_record& rule = entry.second;
    if (rule.rule_id == 0) continue;
    // An occurrence's last token is its first plus the spaces in the expansion,
    // as in _rules_to_list.
    int offset = _count_spaces(&rule.expanded_rule_string);
    rule.spans.reserve(rule.rule_occurrences.size());
    for (int t : rule.rule_occurrences) {
      rule.spans.emplace_back(indexes[t], token_run_end(indexes, t + offset, ts.size(), w_size));
    }
  }
  return rules;
}

//' Find recurring patterns in a time series with RePair or Sequitur
//'
//' Builds a grammar from the words of \code{\link{sax_via_window}} in time order.
//' Each occurrence of a rule spans the series from the start of its first window
//' through the last window represented by its last word. Under "exact" or
//' "mindist", that window starts one point before the next word's window, or
//' is the final window of the series if there is no next word.
//'
//' @inheritParams find_discords_rra
//' @param grammar the grammar to build: "repair" (the default) or "sequitur", one string
//'   in lower case. Any other value is an error.
//' @return The list of rules from \code{\link{str_to_repair_grammar}} or
//'   \code{\link{str_to_sequitur_grammar}}, including R0. The token intervals
//'   are 0-based with both ends included. Each rule also has integer vectors
//'   \code{span_starts} and \code{span_ends}. For every rule other than R0 they hold
//'   one value per element of \code{rule_interval_starts} and in its order: 0-based
//'   series positions with the end excluded, as in \code{\link{find_discords_rra}},
//'   so occurrence i is \code{series[(span_starts[i] + 1):span_ends[i]]}. R0, whose
//'   \code{rule_interval_starts} is -1, has \code{integer(0)} in both.
//'   The runs that no rule covers, which \code{find_discords_rra} reports with
//'   \code{rule_id} -1, are not in the list.
//' @export
//' @examples
//' rules <- series_to_grammar(ecg0606, 100, 4, 4, "exact")
//' counts <- vapply(rules, function(r) length(r$span_starts), integer(1))
//' names(counts) <- vapply(rules, function(r) r$rule_name, character(1))
//' head(sort(counts, decreasing = TRUE))
//' top <- rules[[which.max(counts)]]
//' plot(ecg0606[(top$span_starts[1] + 1):top$span_ends[1]], type = "l")
// [[Rcpp::export]]
Rcpp::List series_to_grammar(NumericVector series, int w_size, int paa_size,
  int a_size, CharacterVector nr_strategy, double n_threshold = 0.01,
  grammar_arg grammar = "repair") {
  _check_series(series, "series");
  _check_window_sax(series.length(), w_size, paa_size, a_size);
  std::vector<double> ts;
  auto rules = series_grammar(series, w_size, paa_size, a_size, nr_strategy,
                              n_threshold, grammar, ts);
  return _rules_to_list(rules, true);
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
//' A factor, a matrix of other than one column or an array of three or more dimensions is
//' an error.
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
//' many times; caching them makes the search faster at a cost of memory: 82 MiB
//' on a series of 35,040 points, about 2.4 KiB per point. The budget is a
//' ceiling, not an allocation: the cache grows only
//' to what the search needs. When it is full, stored spans are still reused and
//' new ones are computed on every call. \code{0} disables the cache and
//' \code{Inf} removes the cap. The results are identical for every setting.
//' @param grammar the grammar whose rules give the candidates: "repair" (the default) or
//' "sequitur", one string in lower case. Any other value is an error. "sequitur" is
//' GrammarViz's default and gives GrammarViz's discords for the same settings;
//' \code{rule_id} is then a rule of \code{\link{str_to_sequitur_grammar}}.
//' @export
//' @references Senin, P., Lin, J., Wang, X., Oates, T., Gandhi, S., Boedihardjo, A.P., Chen, C.,
//' Frankenstein, S., Time series anomaly discovery with grammar-based compression.
//' Proceedings of the 18th International Conference on Extending Database Technology (EDBT),
//' 481-492, 2015. \doi{10.5441/002/edbt.2015.42}
//' @examples
//' discords = find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 1)
//' plot(ecg0606, type = "l", col = "cornflowerblue", main = "ECG 0606")
//' lines(x=c((discords$start[1]+1):discords$end[1]),
//'    y=ecg0606[(discords$start[1]+1):discords$end[1]], col="red")
// [[Rcpp::export]]
Rcpp::DataFrame find_discords_rra(NumericVector series, int w_size, int paa_size,
  int a_size, CharacterVector nr_strategy, double n_threshold = 0.01,
  int discords_num = 3, int seed = -1, double span_cache_mb = 256,
  grammar_arg grammar = "repair"){

  _check_series(series, "series");
  if (!(span_cache_mb >= 0)) {
    stop("'span_cache_mb' must be >= 0 (use Inf for no cap)");
  }
  _check_window_sax(series.length(), w_size, paa_size, a_size);
  _check_discords_num(discords_num);
  std::vector<double> ts;
  auto grammar_rules = series_grammar(series, w_size, paa_size, a_size, nr_strategy,
                                      n_threshold, grammar, ts);

  // making intervals and ranking by the rule use
  // meanwhile build the coverage curve
  //
  std::vector<rule_interval> intervals;
  std::vector<int> coverage_array(ts.size(), 0);
  // As in _rules_to_list, rule ids are consecutive. Visit them in ascending
  // order to break frequency ties as GrammarViz does, skipping R0.
  for (int id = 1; id < (int) grammar_rules.size(); ++id) {
    const auto& spans = grammar_rules.at(id).spans;
    for (const auto& span : spans) {
      int start = span.first;
      int end = span.second;
      for(int i=start; i<end; ++i){ // rule coverage
        coverage_array[i] = coverage_array[i] + 1;
      }
      rule_interval rr;
      rr.rule_id = id;
      rr.start = start;
      rr.end = end;
      // Sort key set at construction (mirrors GrammarViz Java
      // RuleInterval.setCoverage(rule.getRuleIntervals().size()),
      // GrammarVizAnomaly.java:740): RULE FREQUENCY -- the number of
      // occurrences of this interval's grammar rule, NOT per-point coverage.
      // A rule seen once is, by construction, the most anomalous pattern.
      rr.cover = (double) spans.size();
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
  // uncorrelated. To use coverage instead, set each interval's cover to the mean of
  // coverage_array over [start, end).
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

  // A rule interval is a candidate only if some interval of the same length starts
  // outside its exclusion zone [start - length, end). Otherwise every neighbour differs
  // from it in length and each comparison resamples the longer span to the shorter
  // length: on a periodic series the longest rule interval, whose zone leaves no interval
  // of its length, was reported as a discord at a distance PAA had made up
  // (sin(2 * pi * (0:599) / 50), w 50: 203-452 at 0.1418). Zero-coverage runs (rule_id -1)
  // stay candidates; such a run rarely has a twin of its length. It remains a neighbour
  // of the other candidates either way.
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

  int n_windows = (int)ts.size() - w_size + 1;
  std::vector<std::vector<double>> znorm_windows(n_windows);
  for (int wi = 0; wi < n_windows; wi++) {
    _znorm_slice(ts, wi, wi + w_size, n_threshold, znorm_windows[wi]);
  }

  // z-normalized spans, shared by every discord of this search
  // A zero budget stores nothing but still computes spans through the cache's
  // code (span_values into scratch), so every budget runs the same arithmetic
  // and gives identical results on any compiler. (On macOS arm64 the on-the-fly
  // path, since removed, differed from the cached one in the last bit: clang keeps
  // its per-element branching loop scalar and fuses every d * d + res into an
  // fmadd, one rounding per term, while the cached loop vectorizes into fmul
  // plus in-order fadd, two roundings per term as on x86-64.)
  rra_span_cache span_cache(ts, n_threshold, span_cache_mb);

  std::vector<rra_discord_record> discords;

  while((int) discords.size() < discords_num){

    rra_discord_record d = find_best_rra_discord(w_size, grammar_rules,
                              &intervals, &global_visited_positions,
                              &znorm_windows, &eligible, seed, &span_cache);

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
    for(int j=markStart;j<markEnd;j++){
      global_visited_positions.emplace(j);
    }
  }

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
