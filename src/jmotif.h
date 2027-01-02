#ifndef JMOTIF_h
#define JMOTIF_h
//
#include <vector>
#include <deque>
#include <set>
#include <random>
#include <Rcpp.h>
using namespace Rcpp;

// No floating-point contraction (fused multiply-add) in jmotif's own code, so that
// distances match jmotif-sax (Java) bit for bit on every platform. R CMD check warns
// about -ffp-contract=off in Makevars, so the guard lives in the source. gcc fuses
// across statements (-ffp-contract=fast in GNU mode) on targets with FMA, such as
// arm64, hence the gcc pragma. clang fuses only within one expression by default, and
// the sources keep each product in its own statement; the clang pragma keeps clang from
// fusing a + b * c should an edit write one in a single expression again. It holds at
// clang's default and under -ffp-contract=on. Under -ffp-contract=fast clang ignores it
// (Apple clang 21, arm64, measured), so a user who sets that flag in ~/.R/Makevars gets
// fused results.
//
// Every .cpp file in src/ includes this header first; RcppExports.cpp includes it
// through jmotif_types.h.
// Both pragmas apply to every function defined after this point in the translation unit:
// jmotif's own code, and the code of any header first included after jmotif.h. That
// means a std header a .cpp file includes below jmotif.h, unless Rcpp.h or the headers
// above already included it (with gcc 13 and Rcpp 1.1 they include every std header the
// .cpp files name). Functions defined in Rcpp.h and in the headers above
// keep the command-line options.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("fp-contract=off")
#endif
#if defined(__clang__)
#pragma clang fp contract(off)
#endif

//
// A discord whose nearest-neighbour distance is below this value (strictly less) is not
// reported: a distance that small is floating-point round-off between two copies of one
// pattern, so the pattern repeats and is no anomaly. Brute force, HOT-SAX and RRA stop at
// the first such discord and return the ones found before it. jmotif-sax (Java) and saxpy
// use the same value.
//
const double DISCORD_TOLERANCE = 1e-9;

//
// SAX stack
//
NumericVector znorm(NumericVector ts, double threshold);
//
NumericVector paa(NumericVector ts, int paa_num);
//
NumericVector alphabet_to_cuts(int a_size);
//
CharacterVector series_to_chars(NumericVector ts, int a_size);
//
CharacterVector series_to_string(NumericVector ts, int a_size);
//
std::map<int, std::string> sax_via_window(NumericVector ts, int w_size, int paa_size, int a_size,
    CharacterVector nr_strategy, double n_threshold);
//
std::map<int, CharacterVector> sax_by_chunking(NumericVector ts, int paa_size,
                                               int a_size, double n_threshold);

//
// Strings operations
//
char idx_to_letter(int idx);
//
int letter_to_idx(char letter);
//
IntegerVector letters_to_idx(CharacterVector str);
//
bool is_equal_str(CharacterVector a, CharacterVector b);
//
bool is_equal_mindist(CharacterVector a, CharacterVector b);

//
// Distance
//
double euclidean_dist(NumericVector seq1, NumericVector seq2);
//
double early_abandoned_dist(NumericVector seq1, NumericVector seq2, double upper_limit);

//
// SAX-VSM
//
Rcpp::DataFrame series_to_wordbag(NumericVector ts, int w_size, int paa_size, int a_size,
    CharacterVector nr_strategy, double n_threshold);
//
Rcpp::DataFrame manyseries_to_wordbag(NumericMatrix data, int w_size, int paa_size, int a_size,
    CharacterVector nr_strategy, double n_threshold);
//
Rcpp::DataFrame bags_to_tfidf(Rcpp::List data);
//
Rcpp::DataFrame cosine_sim(Rcpp::List data);
//
CharacterVector classify_manyseries(NumericMatrix data, Rcpp::List tfidf, int w_size,
    int paa_size, int a_size, CharacterVector nr_strategy, double n_threshold);
//
Rcpp::List check_tfidf(Rcpp::List tfidf);

//
// Discord
//
// Defines the discord record which consists of its index and the distance to NN
struct discord_record {
  int index;
  double nn_distance;
  double dist_calls;
};
//
// Shuffles [first, first + n) with Fisher-Yates over raw std::mt19937 output, whose values
// the C++ standard fixes; std::shuffle's algorithm is not fixed, so libstdc++ and libc++ gave
// different orders for one seed. Used by VisitRegistry and by RRA's random phase.
void _fisher_yates(int* first, size_t n, std::mt19937& g);
//
class VisitRegistry {
public:
  std::vector<bool> registry;
  std::vector<int> indexes;
  VisitRegistry( int capacity, int seed );
  void markVisited(int start, int end);
  bool isVisited(int idx);
};
//
Rcpp::DataFrame find_discords_brute_force(NumericVector ts, int w_size, int discords_num,
                                          double n_threshold, int seed);
//

//
// HOT-SAX
//
Rcpp::DataFrame find_discords_hotsax(NumericVector ts, int w_size, int paa_size,
                                      int a_size, double n_threshold, int discords_num,
                                      int seed);

//
// REPAIR
//

// the basic work string token
//
class repair_symbol {
public:
  std::string payload;
  int str_index;
  repair_symbol() { // a generic constructor
    str_index = -1;
  };
  repair_symbol(const std::string str, int index); // a more advance constructor
  virtual bool is_guard(){ // if this is a guard? no... overriden in Guard
    return false;
  }
  std::string to_string(){ // get the payload
    return std::string(payload);
  }
};

// the symbol (token) wrapper for the string data structure0
//
class repair_symbol_record {
public:
  repair_symbol* payload;
  repair_symbol_record* prev;
  repair_symbol_record* next;
  repair_symbol_record( repair_symbol* symbol );
};

// the grammar rule
//
class repair_rule {
public:
  int id;
  repair_symbol* first;
  repair_symbol* second;
  std::string expanded_rule_string;
  std::vector<int> occurrences;
  repair_rule(){
    id = -1; first = nullptr; second = nullptr;
  };
  std::string get_rule_string();
};

// the guard symbol: a special symbol that holds the rule
//
class repair_guard: public repair_symbol {
public:
  repair_rule* r;
  repair_guard(repair_rule* rule, int idx){
    r = rule;
    payload = r->get_rule_string();
    str_index = idx;
  }
  bool is_guard(){
    return true;
  }
  std::string get_expanded_string(){
    return r->expanded_rule_string;
  }
};

//
// the priority queue elements...
//
class repair_digram {
public:
  std::string digram;
  int freq;
  int first; // position of the leftmost occurrence in the current string
  repair_digram(const std::string str, int frequency, int first_occurrence);
};

// orders the digrams of one frequency by their leftmost occurrence (the digram
// string only breaks ties that cannot occur: two digrams never start at one position)
struct repair_digram_order {
  bool operator()(const repair_digram* a, const repair_digram* b) const {
    if (a->first != b->first) {
      return a->first < b->first;
    }
    return a->digram < b->digram;
  }
};

//
// Arena/object pool for the RePair working objects.
//
// Every symbol/record/guard/rule/digram the grammar inference allocates was
// previously `new`'d and NEVER freed -- a leak that is benign for a single one-shot call
// but accumulates (20x big_none peaked ~397 MB RSS). The pool owns all of them in
// std::deque containers (NOT std::vector: the algorithm holds raw pointers --
// r0[i]->next, rule->first/second, queue entries -- across many later allocations, and
// deque guarantees stable element addresses where vector realloc would dangle them).
// A single pool, declared as the FIRST local of _str_to_repair_grammar, is destroyed
// LAST (after the result is built), freeing everything in one shot on every exit path
// (normal or exception). Object lifetimes within the call are unchanged.
//
class repair_pool {
public:
  std::deque<repair_symbol> symbols;
  std::deque<repair_symbol_record> records;
  std::deque<repair_guard> guards;
  std::deque<repair_rule> rules;
  std::deque<repair_digram> digrams;
  repair_symbol* new_symbol(const std::string& str, int index) {
    symbols.emplace_back(str, index);
    return &symbols.back();
  }
  repair_symbol_record* new_record(repair_symbol* sym) {
    records.emplace_back(sym);
    return &records.back();
  }
  repair_guard* new_guard(repair_rule* rule, int idx) {
    guards.emplace_back(rule, idx);
    return &guards.back();
  }
  repair_rule* new_rule() {
    rules.emplace_back();
    return &rules.back();
  }
  repair_digram* new_digram(const std::string& str, int freq, int first) {
    digrams.emplace_back(str, freq, first);
    return &digrams.back();
  }
};

//
// the priority queue taking care about repair digrams ordering.
//
// Bucketed by count (Larsson-Moffat): buckets[f] holds every digram whose frequency is
// exactly f, ordered by its leftmost occurrence in the current string; max_count is the
// highest non-empty bucket. dequeue() returns the most frequent digram and, among equally
// frequent ones, the one that occurs first. The order no longer depends on hash-table
// iteration, which differs between C++ standard libraries.
//
class repair_priority_queue {
public:
  std::vector<std::set<repair_digram*, repair_digram_order>> buckets;
  int max_count;                                        // highest non-empty bucket index
  std::unordered_map<std::string, repair_digram*> nodes; // <digram> -> <queued record>
  repair_priority_queue() {
    max_count = 0;
  }
  void enqueue(repair_digram* digram);
  repair_digram* dequeue();
  void update_digram_frequency(std::string *digram_string, int new_value, int new_first);
  bool contains_digram(std::string *digram_string);
};

//
// RRA
//
class rule_record {
public:
  int rule_id;
  std::string rule_string;
  std::string expanded_rule_string;
  std::vector<int> rule_occurrences;
  // [start, end) in series points, in occurrence order. Empty for R0 and string inputs.
  std::vector<std::pair<int, int>> spans;
  rule_record() {
    rule_id = -1;
  }
};

struct rra_discord_record {
  int rule;
  int start;
  int end;
  double nn_distance;
  int distance_calls;
};

std::string _grammar_input(CharacterVector str);
std::unordered_map<int, rule_record> _str_to_repair_grammar(std::string s);
Rcpp::List str_to_repair_grammar(CharacterVector str);
std::unordered_map<int, rule_record> _str_to_sequitur_grammar(std::string s);
Rcpp::List str_to_sequitur_grammar(CharacterVector str);
// the list that str_to_repair_grammar and str_to_sequitur_grammar return; with spans,
// the list that series_to_grammar returns
Rcpp::List _rules_to_list(std::unordered_map<int, rule_record>& rules, bool spans = false);

// The `grammar` argument as the caller gave it. A CharacterVector
// arrives coerced: a factor or a symbol as a string, NULL or a list as an Rcpp error that
// does not name the argument.
struct grammar_arg {
  Rcpp::RObject value;
  grammar_arg(SEXP x) : value(x) {}
  grammar_arg(const char* s) : value(Rcpp::wrap(s)) {}  // the C++ default
};

Rcpp::List series_to_grammar(NumericVector series, int w_size, int paa_size,
  int a_size, CharacterVector nr_strategy, double n_threshold, grammar_arg grammar);
Rcpp::DataFrame find_discords_rra(NumericVector series, int w_size, int paa_size,
  int a_size, CharacterVector nr_strategy, double n_threshold, int discords_num,
  int seed, double span_cache_mb, grammar_arg grammar);

//
// Utilities
//
NumericVector subseries(NumericVector ts, int start, int end);
//
NumericVector interpolate_nan(NumericVector ts);
//
// exported to R for the tests only
void series_length_probe(SEXP x, std::string method);
IntegerVector fisher_yates_order(int seed, int n);
NumericVector uniform_below_draws(int seed, double range, int k);
std::vector<double> rra_span_values(std::vector<double> ts, int len, double n_threshold);
LogicalVector rra_cached(std::vector<double> ts, IntegerVector starts, int len,
                         double n_threshold, double span_cache_mb);
IntegerVector rra_run_ends(std::vector<int> indexes, int ts_size, int w_size);
Rcpp::DataFrame rra_zero_runs(std::vector<int> coverage, int paa_size, int w_size);

// internal high performance computing
//
std::vector<double> _alphabet_to_cuts(int a_size);
int _count_spaces(std::string *s);
double _stdev_pop(const double* x, int n, double mean);
std::vector<double> _znorm(const std::vector<double>& ts, double threshold);
void _znorm_slice(const std::vector<double>& ts, int start, int end,
                  double threshold, std::vector<double>& out);
std::vector<double> _paa2(const std::vector<double>& ts, int paa_num);
void _paa2_range(const std::vector<double>& ts, int start, int end, int paa_num,
                 std::vector<double>& out);
double _early_abandoned_dist(std::vector<double>* seq1, std::vector<double>* seq2,
                             double upper_limit);
// stop() at the first infinite value: "series must be finite, got Inf at index N" + where
void _check_finite(const std::vector<double>& ts, const std::string& where = "");
// a copy of ts with NaN and NA imputed (see interpolate_nan), after _check_finite(ts, where);
// label names the series in the error raised when it holds no other value
std::vector<double> _interpolate_nan(const std::vector<double>& ts, const std::string& label,
                                     const std::string& where = "");
//
std::string _series_to_string(const std::vector<double>& ts,
                              const std::vector<double>& cuts);
bool _is_equal_mindist(std::string a, std::string b);
//
std::unordered_map<int, std::string> _sax_via_window(
    const std::vector<double>& ts, int w_size, int paa_size, int a_size,
    std::string nr_strategy, double n_threshold);
//
// argument checks for the exported functions (stop() on failure)
void _check_series(SEXP x, const char* name);
void _check_window(R_xlen_t series_length, int w_size);
void _check_window_sax(R_xlen_t series_length, int w_size, int paa_size, int a_size);
void _check_discords_num(int discords_num);
void _check_threshold(double threshold, const char* name);
void _check_nr_strategy(CharacterVector nr_strategy);
void _check_grammar(SEXP grammar);
void _check_chunking(R_xlen_t series_length, int paa_size, int a_size);
void _check_alphabet_size(int a_size);
// a double as R prints it in an error message: NA, NaN, Inf, -Inf, or printf's %g
std::string _format_double(double value);
// called once, from R_init_jmotif, when R loads the package
void jmotif_force_symbols(DllInfo* dll);

#endif
