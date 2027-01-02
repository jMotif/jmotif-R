#include <jmotif.h>
#include <cstring>

// A data frame of n rows from finished, named columns, without calling as.data.frame(). It
// gets what data.frame() sets: the class, and row.names c(NA, -n), or integer(0) for no rows.
static DataFrame finish_frame(List columns, int n) {
  columns.attr("class") = "data.frame";
  columns.attr("row.names") = n == 0 ? IntegerVector(0) : IntegerVector::create(NA_INTEGER, -n);
  return DataFrame(columns);
}

// A bag of words as a data frame of its words, in the map's order, and their counts.
static DataFrame bag_frame(const std::map<std::string, int>& word_bag) {
  std::vector<std::string> k;
  std::vector<int> v;
  for(std::map<std::string, int>::const_iterator it = word_bag.begin();
      it != word_bag.end(); ++it) {
    k.push_back(it->first);
    v.push_back(it->second);
  }

  return finish_frame(List::create(Named("words") = k, Named("counts") = v), k.size());
}

static void check_sax_args(R_xlen_t series_length, int w_size, int paa_size, int a_size,
                           CharacterVector nr_strategy, double n_threshold) {
  _check_window_sax(series_length, w_size, paa_size, a_size);
  _check_threshold(n_threshold, "n_threshold");
  _check_nr_strategy(nr_strategy);
}

// Imputes NaN/NA in one series, runs sliding-window SAX and adds its word counts to word_bag.
static void add_series_words(
    const std::vector<double>& ts, int w_size, int paa_size, int a_size,
    const std::string& nr, double n_threshold,
    const std::string& label, const std::string& where,
    std::map<std::string, int>& word_bag) {
  std::unordered_map<int, std::string> sax_map = _sax_via_window(
    _interpolate_nan(ts, label, where), w_size, paa_size, a_size, nr, n_threshold);
  for (std::unordered_map<int, std::string>::const_iterator it = sax_map.begin();
       it != sax_map.end(); ++it) {
    word_bag[it->second] += 1;
  }
}

static void copy_matrix_row(const double* dptr, int nrow, int ncol, int s,
                            std::vector<double>& row) {
  for (int c = 0; c < ncol; c++) {
    row[c] = dptr[(size_t) c * (size_t) nrow + (size_t) s];
  }
}

//' Converts a single time series into a bag of words.
//'
//' @param ts the timeseries.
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
//' @export
//' @references Senin Pavel and Malinchik Sergey,
//' SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model.
//' Data Mining (ICDM), 2013 IEEE 13th International Conference on, pp.1175,1180, 7-10 Dec. 2013.
//' @references Salton, G., Wong, A., Yang., C.,
//' A vector space model for automatic indexing. Commun. ACM 18, 11, 613-620, 1975.
//' @examples
//' data(CBF)
//' sample <- CBF[["data_test"]][CBF[["labels_test"]] == 1, ][1, ]
//' series_to_wordbag(sample, 60, 6, 6, "exact", 0.01)
// [[Rcpp::export]]
Rcpp::DataFrame series_to_wordbag(
    NumericVector ts, int w_size, int paa_size, int a_size,
    CharacterVector nr_strategy, double n_threshold) {

  _check_series(ts, "ts");
  check_sax_args(ts.length(), w_size, paa_size, a_size, nr_strategy, n_threshold);

  std::map<std::string, int> word_bag;
  add_series_words(Rcpp::as<std::vector<double>>(ts), w_size, paa_size, a_size,
                   Rcpp::as<std::string>(nr_strategy), n_threshold, "'ts'", "", word_bag);

  return bag_frame(word_bag);

}


//' Converts a set of time-series into a single bag of words.
//'
//' @param data the timeseries data, row-wise. An infinite value is an error; \code{NaN} and
//' \code{NA} in each row are imputed first; see \code{\link{interpolate_nan}}.
//' @param w_size the sliding window size.
//' @param paa_size the PAA size.
//' @param a_size the alphabet size.
//' @param nr_strategy the numerosity reduction strategy: "none", "exact" or "mindist", in
//' lower case. Any other value is an error.
//' @param n_threshold the z-normalization threshold, a finite number > 0; see
//' \code{\link{znorm}}. 0, a negative value, \code{Inf}, \code{NaN} or \code{NA} is an
//' error.
//' @export
//' @references Senin Pavel and Malinchik Sergey,
//' SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model.
//' Data Mining (ICDM), 2013 IEEE 13th International Conference on, pp.1175,1180, 7-10 Dec. 2013.
//' @references Salton, G., Wong, A., Yang., C.,
//' A vector space model for automatic indexing. Commun. ACM 18, 11, 613-620, 1975.
//' @examples
//' data(CBF)
//' train <- CBF[["data_train"]]
//' manyseries_to_wordbag(train[CBF[["labels_train"]] == 1, ], 60, 6, 6, "exact", 0.01)
// [[Rcpp::export]]
Rcpp::DataFrame manyseries_to_wordbag(
    NumericMatrix data, int w_size, int paa_size, int a_size,
    CharacterVector nr_strategy, double n_threshold) {

  // every row has ncol points
  int nrow = data.nrow();
  int ncol = data.ncol();
  check_sax_args(ncol, w_size, paa_size, a_size, nr_strategy, n_threshold);
  std::string nr = Rcpp::as<std::string>(nr_strategy);

  std::map<std::string, int> word_bag; // the result
  const double* dptr = data.begin();
  std::vector<double> row((size_t) ncol);

  for (int s = 0; s < nrow; s++) {
    copy_matrix_row(dptr, nrow, ncol, s, row);
    std::string label = "row " + std::to_string(s + 1) + " of 'data'";
    add_series_words(row, w_size, paa_size, a_size, nr, n_threshold,
                     label, " in " + label, word_bag);
  }

  return bag_frame(word_bag);

}

static CharacterVector word_column(SEXP x) {
  if (!Rf_isString(x)) {
    throw Rcpp::not_compatible("Expecting a string vector: [type=%s; required=STRSXP].",
                               Rf_type2char(TYPEOF(x)));
  }
  return CharacterVector(x);
}

// A factor would be read as its integer codes.
static SEXP count_column(SEXP x, const std::string& where) {
  if (Rf_isFactor(x)) stop("the counts in " + where + " must not be a factor");
  return x;
}

// A word is a non-missing, non-empty string of ASCII bytes. It ends at the first NUL even
// if an old save file declares more bytes.
static void stop_bad_word(R_xlen_t i, const char* where) {
  stop("the word in row " + std::to_string(i + 1) + " of " + where +
       " must be a non-missing, non-empty ASCII string");
}

// A class label is a string of ASCII bytes. Labels pass through as bytes, so a non-ASCII one
// would come back without its encoding mark.
static void check_class_labels(const std::vector<std::string>& labels, const char* where) {
  for (size_t k = 0; k < labels.size(); k++) {
    unsigned char bits = 0;
    for (unsigned char c : labels[k]) bits |= c;
    if (bits > 0x7f) {
      stop("class label " + std::to_string(k + 1) + " of " + where + " must be an ASCII string");
    }
  }
}

// The word check, for callers that do not hash the word; WordIndex::locate checks as it hashes.
static void check_word(SEXP word, R_xlen_t i, const char* where) {
  const char* p = CHAR(word);
  size_t len = std::strlen(p);
  unsigned char bits = 0;
  for (size_t k = 0; k < len; k++) bits |= (unsigned char) p[k];
  if (word == NA_STRING || len == 0 || bits > 0x7f) stop_bad_word(i, where);
}

// Checks a training bag's column lengths, words and counts, then sums the counts of each word.
// The bag is read as a list: a cast to a data frame would recycle a short column first.
static std::map<std::string, int> read_bag(List columns, const std::string& where) {
  CharacterVector column = word_column(columns["words"]);
  const SEXP* wptr = RCPP_STRING_PTR(column);
  NumericVector counts = Rcpp::as<NumericVector>(count_column(columns["counts"], where));
  if (column.size() != counts.size()) {
    stop("the words and counts in " + where + " must have the same length");
  }
  // Every word is checked before the value of any count, so a bad word is reported first.
  for (R_xlen_t i = 0; i < column.size(); i++) {
    check_word(wptr[i], i, where.c_str());
  }
  std::map<std::string, int> bag;
  for (R_xlen_t i = 0; i < column.size(); i++) {
    double c = counts[i];
    if (!(std::isfinite(c) && c == std::floor(c) && c >= 0)) {
      stop("the counts in " + where + " must be whole numbers >= 0, got " +
           _format_double(c));
    }
    int& total = bag[CHAR(wptr[i])];
    if (c > INT_MAX - total) {
      stop("the total for word \"" + std::string(CHAR(wptr[i])) + "\" in " + where +
           " must be at most " + std::to_string(INT_MAX));
    }
    total = total + (int) c;
  }
  return bag;
}

// The number of bags in which a word's count is above 0.
static inline unsigned count_docs_with_word(const std::vector<int>& e_counts) {
  unsigned docs_with_word = 0;
  for(unsigned k=0; k<e_counts.size(); k++){
    if(e_counts[k] > 0){
      docs_with_word++;
    }
  }
  return docs_with_word;
}

//' Computes a TF-IDF weight vectors for a set of word bags.
//'
//' @param data the list containing the input word bags, one per class, each named by its
//' class label, which must be an ASCII string.
//' Two bags with the same name are an error, and so is a count that is negative or
//' not a whole number. Each bag must have equally long \code{words} and \code{counts}
//' columns. The \code{counts} column holds numbers (integer or double); a factor is an error.
//' Each word must be a non-missing, non-empty ASCII string.
//' Counts for duplicate words are summed. A total above
//' \code{.Machine$integer.max} for any word in a bag is an error.
//' @export
//' @references Senin Pavel and Malinchik Sergey,
//' SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model.
//' Data Mining (ICDM), 2013 IEEE 13th International Conference on, pp.1175,1180, 7-10 Dec. 2013.
//' @references Salton, G., Wong, A., Yang., C.,
//' A vector space model for automatic indexing. Commun. ACM 18, 11, 613-620, 1975.
//' @examples
//' bag1 = data.frame(
//'    "words" = c("this", "is", "a", "sample"),
//'    "counts" = c(1, 1, 2, 1),
//'    stringsAsFactors = FALSE
//'    )
//' bag2 = data.frame(
//'    "words" = c("this", "is", "another", "example"),
//'    "counts" = c(1, 1, 2, 3),
//'    stringsAsFactors = FALSE
//'    )
//' ll = list("bag1" = bag1, "bag2" = bag2)
//' tfidf = bags_to_tfidf(ll)
// [[Rcpp::export]]
Rcpp::DataFrame bags_to_tfidf(Rcpp::List data) {

  // the classes labels
  std::vector<std::string> class_names =
    Rcpp::as< std::vector<std::string> > (data.names());
  check_class_labels(class_names, "'data'");
  // a second bag with the same name was read as the first one
  std::set<std::string> seen;
  for (unsigned i = 0; i < class_names.size(); i++) {
    if (!seen.insert(class_names[i]).second) {
      stop("'data' holds two bags named \"" + class_names[i] + "\"; bag names must differ");
    }
  }

  // iterate over the list elements building the global word entry count matrix
  //
  std::map<std::string, std::vector<int> > counts;
  for(unsigned i = 0; i < class_names.size(); i++) {

    Rcpp::List bag = data[class_names[i]];
    for (const auto& entry : read_bag(bag, "bag \"" + class_names[i] + "\"")) {
      std::vector<int>& row = counts[entry.first];
      if (row.empty()) {
        row.resize(class_names.size());
      }
      row[i] = entry.second;
    }
  }

  // count the amount on non-zero entries in this table
  int non_zero_entries = 0;
  for(std::map<std::string, std::vector<int> >::iterator it = counts.begin();
      it != counts.end(); ++it) {
    if(count_docs_with_word(it->second) != it->second.size()){
      non_zero_entries++;
    }
  }

  // RESULT: the words in tfidf table
  //
  std::vector<std::string> res_words(non_zero_entries);

  // RESULT: the tfidf coefficients data structure
  //
  // Keep the output columns in class order throughout.
  std::vector<NumericVector> tfidf;
  tfidf.reserve(class_names.size());
  for (size_t k = 0; k < class_names.size(); ++k) {
    tfidf.emplace_back(non_zero_entries);
  }

  int counter = 0;
  for(std::map<std::string, std::vector<int> >::iterator it = counts.begin();
      it != counts.end(); ++it) {
    const std::vector<int>& e_counts = it->second;

    // count docs which contain that word
    unsigned docs_with_word = count_docs_with_word(e_counts);
    if(docs_with_word == e_counts.size()){
      continue;
    }

    res_words[counter] = it->first;

    // compute the tfidf for each of the elements
    for(unsigned k=0; k<e_counts.size(); k++){
      if(e_counts[k] != 0){
        double tf = log(1.0 + (double) e_counts[k]);
        double idf = log( (double) e_counts.size() / (double) docs_with_word);
        tfidf[k][counter] = tf * idf;
      }
    }

    counter++;
  }

  // the words, then one column of weights per class
  Rcpp::List pre_res(class_names.size() + 1);
  CharacterVector df_names(class_names.size() + 1);
  pre_res[0] = res_words;
  df_names[0] = "words";
  for(unsigned k=0;k<class_names.size();k++){
    pre_res[1+k] = tfidf[k];
    df_names[1+k] = class_names[k];
  }

  pre_res.names() = df_names;
  return finish_frame(pre_res, non_zero_entries);
}

static const uint64_t EXACT_DOUBLE_INT_MAX = (uint64_t) 1 << 53;

// 64-bit hash of a word, eight bytes at a time; the multipliers are those of splitmix64.
// It has no seed: only the order of the slots depends on it, and no result depends on that.
// ORs the bytes read into bits, so the caller can test the word's high bits (HIGH_BITS)
// without a second pass.
static const uint64_t HIGH_BITS = 0x8080808080808080ULL;

static inline uint64_t hash_bytes(const char* p, size_t len, uint64_t& bits) {
  uint64_t h = 0x9e3779b97f4a7c15ULL ^ (uint64_t) len;
  while (len > 0) {
    uint64_t v = 0;
    if (len >= 8) {
      std::memcpy(&v, p, 8);
      p += 8;
      len -= 8;
    } else {
      for (size_t i = 0; i < len; i++) v = (v << 8) | (unsigned char) p[i];
      len = 0;
    }
    bits |= v;
    h ^= v;
    h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 31;
  }
  h *= 0x94d049bb133111ebULL;
  h ^= h >> 31;
  return h;
}

// Open-addressed hash table keyed by a word's bytes (CHAR up to the first NUL): R strings
// with equal bytes are one word. Slot::ptr points into the caller's CharacterVector, kept
// alive by the caller; null marks an empty slot (CHAR is never null). The table has at least
// two slots per word, so it never fills or grows. Slot::hash is 32 bits of the word's hash;
// comparing it first spares a string compare at nearly every occupied slot a lookup passes.
template <typename V>
struct WordIndex {
  struct Slot {
    const char* ptr = nullptr;
    V value{};
    uint32_t hash = 0;
  };
  std::vector<Slot> slots;
  size_t mask = 0;

  void init(R_xlen_t n) {
    size_t cap = 16;
    while (cap < (size_t) n * 2) cap <<= 1;
    slots.assign(cap, Slot());
    mask = cap - 1;
  }

  size_t probe(const char* p, uint64_t h64, uint32_t& h32) const {
    h32 = (uint32_t) (h64 ^ (h64 >> 32));
    size_t idx = (size_t) h64 & mask;
    while (slots[idx].ptr != nullptr) {
      if (slots[idx].hash == h32 && std::strcmp(slots[idx].ptr, p) == 0) break;
      idx = (idx + 1) & mask;
    }
    return idx;
  }

  // The slot that holds the word s of row i, or the empty slot where it belongs; insert
  // claims an empty one. Stops if s is missing, empty or non-ASCII (see stop_bad_word).
  Slot& locate(SEXP s, R_xlen_t i, const char* where, bool insert = false) {
    const char* p = CHAR(s);
    size_t len = std::strlen(p);
    uint64_t bits = 0;
    uint64_t h64 = hash_bytes(p, len, bits);
    if (s == NA_STRING || len == 0 || (bits & HIGH_BITS)) stop_bad_word(i, where);
    uint32_t h32;
    size_t idx = probe(p, h64, h32);
    if (insert && slots[idx].ptr == nullptr) {
      slots[idx].ptr = p;
      slots[idx].hash = h32;
    }
    return slots[idx];
  }
};

// The query bag as a hash table: a lookup per model word is most of cosine_sim's time.
struct ByteBag {
  using Slot = WordIndex<int>::Slot;
  Rcpp::CharacterVector words;
  WordIndex<int> index;
  uint64_t total_sq = 0;
  bool exact_norm = true;

  void add(SEXP s, R_xlen_t i, double c, const std::string& where) {
    Slot& slot = index.locate(s, i, where.c_str(), true);
    if (c > INT_MAX - slot.value) {
      stop("the total for word \"" + std::string(CHAR(s)) + "\" in " + where +
           " must be at most " + std::to_string(INT_MAX));
    }
    int old_c = slot.value;
    int new_c = old_c + (int) c;
    slot.value = new_c;
    if (exact_norm) {
      uint64_t delta = (uint64_t) new_c * (uint64_t) new_c -
                       (uint64_t) old_c * (uint64_t) old_c;
      if (delta > EXACT_DOUBLE_INT_MAX - total_sq) exact_norm = false;
      else total_sq += delta;
    }
  }

  // The bag is read as a list, as in read_bag().
  void build(List columns, const std::string& where) {
    words = word_column(columns["words"]);
    const SEXP* wptr = RCPP_STRING_PTR(words);
    R_xlen_t n = words.size();
    std::vector<double> counts =
      Rcpp::as<std::vector<double> >(count_column(columns["counts"], where));
    if ((R_xlen_t) counts.size() != n) {
      stop("the words and counts in " + where + " must have the same length");
    }
    index.init(n);
    for (R_xlen_t i = 0; i < n; i++) {
      double c = counts[i];
      if (!(std::isfinite(c) && c == std::floor(c) && c >= 0)) {
        stop("the counts in " + where + " must be whole numbers >= 0, got " +
             _format_double(c));
      }
      add(wptr[i], i, c, where);
    }
  }

  // Writes the bag's count of each model word to wc (zeroed by the caller) and returns the
  // squared query norm. Up to 2^53 the norm is the integer sum from build(): every partial
  // sum is exact in a double, so order does not matter. Above it the sum is in doubles and
  // its last bits depend on the order, which is part of the result: matched words in model
  // row order, then the rest in strcmp order.
  double fill_counts(const SEXP* wptr, R_xlen_t n_words, double* wc) {
    double norm_a_squared = exact_norm ? (double) total_sq : 0.0;
    std::vector<char> matched(exact_norm ? 0 : index.slots.size(), 0);
    for (R_xlen_t i = 0; i < n_words; i++) {
      Slot& slot = index.locate(wptr[i], i, "the TF-IDF model");
      if (slot.ptr != nullptr) {
        double a = (double) slot.value;
        wc[i] = a;
        if (!exact_norm) {
          matched[&slot - index.slots.data()] = 1;
          double aa = a * a;
          norm_a_squared = norm_a_squared + aa;
        }
      }
    }
    if (!exact_norm) {
      std::vector<const Slot*> rest;
      for (size_t j = 0; j < index.slots.size(); j++) {
        if (index.slots[j].ptr != nullptr && !matched[j]) rest.push_back(&index.slots[j]);
      }
      std::sort(rest.begin(), rest.end(), [](const Slot* a, const Slot* b) {
        return std::strcmp(a->ptr, b->ptr) < 0;
      });
      for (const Slot* slot : rest) {
        double a = (double) slot->value;
        double aa = a * a;
        norm_a_squared = norm_a_squared + aa;
      }
    }
    return norm_a_squared;
  }
};

// Product in its own statement, so clang does not fuse it into an FMA (see jmotif.h).
static inline void add_product(double& acc, double x, double y) {
  double prod = x * y;
  acc = acc + prod;
}

static inline double finish_cosine(double sum_a_dot_b, double norm_a, double norm_b) {
  if (norm_a == 0.0 || norm_b == 0.0) return 0.0;
  return sum_a_dot_b / (norm_a * norm_b);
}

static inline void check_tfidf_column_length(R_xlen_t col_size, R_xlen_t n_words,
                                             const std::string& name) {
  if (col_size != n_words) {
    stop("the TF-IDF column \"" + name + "\" must have the same length as words");
  }
}

// A TF-IDF model indexed by word bytes for repeated scoring in classify_manyseries().
// Checks words, class labels and column lengths once, with the same errors and order as
// cosine_sim().
struct TfidfModel {
  struct Match {
    R_xlen_t row;
    int count;
  };
  WordIndex<R_xlen_t> index;
  std::vector<std::string> classes;
  std::vector<NumericVector> values;
  std::vector<double> norm_b;

  void build(const Rcpp::List& tfidf) {
    CharacterVector words = word_column(tfidf["words"]);
    const SEXP* wptr = RCPP_STRING_PTR(words);
    R_xlen_t n_words = words.size();
    index.init(n_words);
    for (R_xlen_t i = 0; i < n_words; i++) {
      index.locate(wptr[i], i, "the TF-IDF model", true).value = i;
    }
    classes = Rcpp::as<std::vector<std::string>>(tfidf.names());
    classes.erase(classes.begin());
    check_class_labels(classes, "the TF-IDF model");
    size_t n_classes = classes.size();
    values.reserve(n_classes);
    norm_b.reserve(n_classes);
    for (size_t k = 0; k < n_classes; k++) {
      NumericVector col = tfidf[k + 1];
      check_tfidf_column_length(col.size(), n_words, classes[k]);
      const double* tv = col.begin();
      double norm_b_squared = 0.0;
      for (R_xlen_t j = 0; j < n_words; j++) {
        add_product(norm_b_squared, tv[j], tv[j]);
      }
      values.push_back(col);
      norm_b.push_back(std::sqrt(norm_b_squared));
    }
  }

  // Returns the winning class index, or -1 for NA_character_ (no classes, or every class has
  // the same cosine).
  int classify_bag(const std::map<std::string, int>& word_bag,
                   std::vector<Match>& matches) const {
    size_t n_classes = classes.size();

    matches.clear();
    double norm_a_squared = 0.0;
    bool sorted = true;
    R_xlen_t prev_row = -1;
    for (std::map<std::string, int>::const_iterator it = word_bag.begin();
         it != word_bag.end(); ++it) {
      double a = (double) it->second;
      add_product(norm_a_squared, a, a);
      uint64_t bits = 0;
      uint64_t h64 = hash_bytes(it->first.c_str(), it->first.size(), bits);
      uint32_t h32;
      const WordIndex<R_xlen_t>::Slot& slot =
        index.slots[index.probe(it->first.c_str(), h64, h32)];
      if (slot.ptr != nullptr) {
        if (slot.value < prev_row) sorted = false;
        prev_row = slot.value;
        matches.push_back(Match{slot.value, it->second});
      }
    }

    if (!sorted) {
      std::sort(matches.begin(), matches.end(),
                [](const Match& a, const Match& b) { return a.row < b.row; });
    }
    double norm_a = std::sqrt(norm_a_squared);

    double best_cos = -HUGE_VAL;
    size_t best_k = 0;
    bool all_same = true;
    for (size_t k = 0; k < n_classes; k++) {
      const double* tv = values[k].begin();
      double sum_a_dot_b = 0.0;
      for (size_t i = 0; i < matches.size(); i++) {
        add_product(sum_a_dot_b, (double) matches[i].count, tv[matches[i].row]);
      }
      double cos_k = finish_cosine(sum_a_dot_b, norm_a, norm_b[k]);
      if (k && cos_k != best_cos) all_same = false;
      if (cos_k > best_cos) {
        best_cos = cos_k;
        best_k = k;
      }
    }
    return all_same ? -1 : (int) best_k;
  }
};

//' Computes the cosine similarity between a bag of words and a set of TF-IDF weight vectors.
//'
//' @param data the list containing a word-bag and the TF-IDF object. The bag must
//' have equally long \code{words} and \code{counts} columns. The \code{counts} column holds
//' numbers (integer or double); a factor is an error. Counts must be finite, non-negative
//' whole numbers. Counts for duplicate words are summed. A total
//' above \code{.Machine$integer.max} for any word is an error. Each TF-IDF column
//' must have the same length as the model's words. Each word in the bag or model
//' must be a non-missing, non-empty ASCII string. Each class label of the model must
//' be an ASCII string. Nothing else about the model's
//' words is checked: a word on two rows of the model is used on both, and the
//' result is then not a cosine. \code{\link{check_tfidf}} checks a model that
//' \code{\link{bags_to_tfidf}} did not build.
//' Words outside the model contribute to the query norm.
//' @export
//' @references Senin Pavel and Malinchik Sergey,
//' SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model.
//' Data Mining (ICDM), 2013 IEEE 13th International Conference on, pp.1175,1180, 7-10 Dec. 2013.
//' @references Salton, G., Wong, A., Yang., C.,
//' A vector space model for automatic indexing. Commun. ACM 18, 11, 613-620, 1975.
//' @examples
//' data(CBF)
//' w <- 60; p <- 6; a <- 6
//' train <- CBF[["data_train"]]
//' bag1 <- manyseries_to_wordbag(train[CBF[["labels_train"]] == 1, ], w, p, a, "exact", 0.01)
//' bag2 <- manyseries_to_wordbag(train[CBF[["labels_train"]] == 2, ], w, p, a, "exact", 0.01)
//' bag3 <- manyseries_to_wordbag(train[CBF[["labels_train"]] == 3, ], w, p, a, "exact", 0.01)
//' tfidf <- bags_to_tfidf(list(cylinder = bag1, bell = bag2, funnel = bag3))
//' sample <- CBF[["data_test"]][CBF[["labels_test"]] == 3, ][1, ]
//' bag <- series_to_wordbag(sample, w, p, a, "exact", 0.01)
//' cosine_sim(list(bag = bag, tfidf = tfidf))
// [[Rcpp::export]]
Rcpp::DataFrame cosine_sim(Rcpp::List data) {

  Rcpp::List bag_list = data["bag"];
  ByteBag bag;
  bag.build(bag_list, "'bag'");

  // A plain list must keep its class names too.
  Rcpp::List tfidf = data["tfidf"];
  CharacterVector words = word_column(tfidf["words"]);
  const SEXP* wptr = RCPP_STRING_PTR(words);
  R_xlen_t n_words = words.size();
  std::vector<double> wordbag_counts((size_t) n_words, 0.0);
  double* wc = wordbag_counts.data();
  double norm_a_squared = bag.fill_counts(wptr, n_words, wc);

  std::vector<std::string> class_names = Rcpp::as<std::vector<std::string>>(tfidf.names());
  class_names.erase(class_names.begin());
  check_class_labels(class_names, "the TF-IDF model");
  double norm_a = sqrt(norm_a_squared);

  // computing cosines
  size_t n_classes = class_names.size();
  NumericVector cosines(n_classes);
  for (size_t k = 0; k < n_classes; k++) {
    NumericVector tfidf_values = tfidf[k + 1];
    check_tfidf_column_length(tfidf_values.size(), n_words, class_names[k]);
    const double* tv = tfidf_values.begin();
    double norm_b_squared = 0;
    double sum_a_dot_b = 0;
    for (R_xlen_t j = 0; j < n_words; j++) {
      double a = wc[j];
      double b = tv[j];
      add_product(sum_a_dot_b, a, b);
      add_product(norm_b_squared, b, b);
    }
    if (std::isnan(sum_a_dot_b) || std::isnan(norm_b_squared)) {
      // A NaN or NA weight makes the sums NaN. Which of the two returns is the payload of the
      // last NaN product in row order; the loop above leaves that to the compiler. Sum by rule.
      sum_a_dot_b = 0;
      norm_b_squared = 0;
      for (R_xlen_t j = 0; j < n_words; j++) {
        double a = wc[j];
        double b = tv[j];
        double ab = a * b;
        double bb = b * b;
        sum_a_dot_b = std::isnan(ab) ? ab : (sum_a_dot_b + ab);
        norm_b_squared = std::isnan(bb) ? bb : (norm_b_squared + bb);
      }
    }
    cosines[k] = finish_cosine(sum_a_dot_b, norm_a, sqrt(norm_b_squared));
  }

  return finish_frame(List::create(Named("classes") = class_names, Named("cosines") = cosines),
                      n_classes);

}

//' Classifies a set of time series against a TF-IDF model.
//'
//' Checks the model once and picks a label from each row's cosines.
//'
//' @param data a numeric matrix, one series per row.
//' An infinite value is an error; \code{NaN} and \code{NA} in each row are imputed first;
//' see \code{\link{interpolate_nan}}.
//' @param tfidf the TF-IDF model: the data frame returned by \code{\link{bags_to_tfidf}}.
//' Each TF-IDF column must have the same length as the model's words, each word must
//' be a non-missing, non-empty ASCII string, and each class label must be an ASCII
//' string. For a model from outside,
//' \code{\link{check_tfidf}} checks the words.
//' @param w_size the sliding window size.
//' @param paa_size the PAA size.
//' @param a_size the alphabet size.
//' @param nr_strategy the numerosity reduction strategy: "none", "exact" or "mindist", in
//' lower case. Any other value is an error.
//' @param n_threshold the z-normalization threshold, a finite number > 0 (default 0.01);
//' see \code{\link{znorm}}.
//' @return A character vector with one element per row of \code{data}, in row order: the
//' name of the class with the largest cosine that \code{\link{cosine_sim}} gives for the
//' row's bag; among classes that tie for the largest, the first in the model's column
//' order; \code{NA_character_} when every class has the same cosine (for example when no
//' word of the row is in the model).
//' @export
//' @references Senin Pavel and Malinchik Sergey,
//' SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model.
//' Data Mining (ICDM), 2013 IEEE 13th International Conference on, pp.1175,1180, 7-10 Dec. 2013.
//' @references Salton, G., Wong, A., Yang., C.,
//' A vector space model for automatic indexing. Commun. ACM 18, 11, 613-620, 1975.
//' @examples
//' data(CBF)
//' w <- 60; p <- 6; a <- 6
//' train <- CBF[["data_train"]]
//' bag1 <- manyseries_to_wordbag(train[CBF[["labels_train"]] == 1, ], w, p, a, "exact", 0.01)
//' bag2 <- manyseries_to_wordbag(train[CBF[["labels_train"]] == 2, ], w, p, a, "exact", 0.01)
//' bag3 <- manyseries_to_wordbag(train[CBF[["labels_train"]] == 3, ], w, p, a, "exact", 0.01)
//' tfidf <- bags_to_tfidf(list("1" = bag1, "2" = bag2, "3" = bag3))
//' predicted <- classify_manyseries(CBF[["data_test"]], tfidf, w, p, a, "exact")
//' mean(predicted == CBF[["labels_test"]])
// [[Rcpp::export]]
CharacterVector classify_manyseries(
    NumericMatrix data, Rcpp::List tfidf, int w_size, int paa_size, int a_size,
    CharacterVector nr_strategy, double n_threshold = 0.01) {

  int nrow = data.nrow();
  int ncol = data.ncol();
  check_sax_args(ncol, w_size, paa_size, a_size, nr_strategy, n_threshold);
  std::string nr = Rcpp::as<std::string>(nr_strategy);

  TfidfModel model;
  model.build(tfidf);

  CharacterVector class_chars = Rcpp::wrap(model.classes);
  CharacterVector labels(nrow, NA_STRING);
  const double* dptr = data.begin();
  std::vector<double> row((size_t) ncol);
  std::map<std::string, int> word_bag;
  std::vector<TfidfModel::Match> matches;

  for (int s = 0; s < nrow; s++) {
    copy_matrix_row(dptr, nrow, ncol, s, row);
    word_bag.clear();
    std::string label = "row " + std::to_string(s + 1) + " of 'data'";
    add_series_words(row, w_size, paa_size, a_size, nr, n_threshold,
                     label, " in " + label, word_bag);
    int winner = model.classify_bag(word_bag, matches);
    if (winner >= 0) SET_STRING_ELT(labels, s, STRING_ELT(class_chars, winner));
  }

  return labels;
}

//' Checks the words of a TF-IDF model.
//'
//' \code{\link{cosine_sim}} checks only that each word of a model is a non-missing,
//' non-empty ASCII string. This function also stops on a word that is on two rows
//' of the model, and on an ASCII word marked \code{"bytes"}: R code cannot make one,
//' but a file in a save format from before R 1.4.0 can hold one. A model from
//' \code{\link{bags_to_tfidf}} passes; check a model that was built by hand or read
//' from a file.
//'
//' @param tfidf the TF-IDF model: a data frame or a list with a character column
//' \code{words}.
//' @return \code{tfidf}, invisibly. A model that fails is an error that names the row
//' or rows.
//' @export
//' @examples
//' bag1 <- data.frame(words = c("a", "b"), counts = c(1, 2), stringsAsFactors = FALSE)
//' bag2 <- data.frame(words = c("a", "c"), counts = c(3, 1), stringsAsFactors = FALSE)
//' tfidf <- check_tfidf(bags_to_tfidf(list(one = bag1, two = bag2)))
//' twice <- list(words = c("b", "b"), one = c(1, 2))
//' try(check_tfidf(twice))
// [[Rcpp::export(invisible = true)]]
Rcpp::List check_tfidf(Rcpp::List tfidf) {
  CharacterVector words = word_column(tfidf["words"]);
  const SEXP* wptr = RCPP_STRING_PTR(words);
  // Encoding() also reports the mark beside a latin1 or UTF-8 flag; Rf_getCharCE does not.
  Rcpp::Function encoding = Rcpp::Environment::base_env()["Encoding"];
  CharacterVector marks = encoding(words);
  std::map<std::string, R_xlen_t> rows;
  for (R_xlen_t i = 0; i < words.size(); i++) {
    check_word(wptr[i], i, "the TF-IDF model");
    std::string word = CHAR(wptr[i]);
    if (marks[i] == "bytes") {
      stop("the word in row " + std::to_string(i + 1) +
           " of the TF-IDF model is marked as bytes");
    }
    // Compared by bytes: R's duplicate search can miss a repeat among strings from an
    // old save file.
    auto seen = rows.emplace(word, i + 1);
    if (!seen.second) {
      stop("the TF-IDF model holds word \"" + word + "\" in rows " +
           std::to_string(seen.first->second) + " and " + std::to_string(i + 1) +
           "; model words must be unique");
    }
  }
  return tfidf;
}
