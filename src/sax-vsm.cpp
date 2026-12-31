#include <jmotif.h>
#include <cstring>

//' Converts a single time series into a bag of words.
//'
//' @param ts the timeseries.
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
//' @useDynLib jmotif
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

  _check_window_sax(ts.length(), w_size, paa_size, a_size);
  _check_threshold(n_threshold, "n_threshold");
  _check_nr_strategy(nr_strategy);

  std::unordered_map<int, std::string> sax_map = _sax_via_window(
    _interpolate_nan(Rcpp::as<std::vector<double>>(ts), "'ts'"), w_size, paa_size, a_size,
    Rcpp::as<std::string>(nr_strategy), n_threshold);

  std::map<std::string, int> word_bag;
  for(std::unordered_map<int, std::string>::iterator it = sax_map.begin();
      it != sax_map.end(); ++it) {
    if (word_bag.find(it->second) == word_bag.end()){
      word_bag.insert(std::make_pair(it->second, 1));
    }else{
      word_bag[it->second] += 1;
    }
  }

  std::vector<std::string> k;
  std::vector<int> v;
  for(std::map<std::string, int>::iterator it = word_bag.begin();
      it != word_bag.end(); ++it) {
    k.push_back(it->first);
    v.push_back(it->second);
  }

  return Rcpp::DataFrame::create( Named("words")= k,
                                  Named("counts") = v,
                                  Named("stringsAsFactors") = false);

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
//' @useDynLib jmotif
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
  _check_window_sax(data.ncol(), w_size, paa_size, a_size);
  _check_threshold(n_threshold, "n_threshold");
  _check_nr_strategy(nr_strategy);

  std::map<std::string, int> word_bag; // the result

  for(int s=0; s<data.nrow(); s++){

    NumericVector ts = data.row(s);

    std::string label = "row " + std::to_string(s + 1) + " of 'data'";
    std::unordered_map<int, std::string> sax_map = _sax_via_window(
      _interpolate_nan(Rcpp::as<std::vector<double>>(ts), label, " in " + label), w_size,
      paa_size, a_size,
      Rcpp::as<std::string>(nr_strategy), n_threshold);

    for(std::unordered_map<int, std::string>::iterator it = sax_map.begin();
        it != sax_map.end(); ++it) {
      if (word_bag.find(it->second) == word_bag.end()){
        word_bag.insert(std::make_pair(it->second, 1));
      }else{
        word_bag[it->second] += 1;
      }
    }
  }

  std::vector<std::string> k;
  std::vector<int> v;
  for(std::map<std::string, int>::iterator it = word_bag.begin();
      it != word_bag.end(); ++it) {
    k.push_back(it->first);
    v.push_back(it->second);
  }

  return Rcpp::DataFrame::create( Named("words")= k,
                                  Named("counts") = v,
                                  Named("stringsAsFactors") = false);

}

struct BagCount {
  int count = 0;
  R_xlen_t row = 0;
};

// Check column lengths and counts, then sum duplicate words in training and query bags.
static std::map<std::string, BagCount> read_bag(DataFrame df, const std::string& where) {
  std::vector<std::string> words = Rcpp::as<std::vector<std::string> >(df["words"]);
  std::vector<double> counts = Rcpp::as<std::vector<double> >(df["counts"]);
  if (words.size() != counts.size()) {
    stop("the words and counts in " + where + " must have the same length");
  }
  std::map<std::string, BagCount> bag;
  for (size_t i = 0; i < words.size(); i++) {
    double c = counts[i];
    if (!(std::isfinite(c) && c == std::floor(c) && c >= 0)) {
      stop("the counts in " + where + " must be whole numbers >= 0, got " +
           _format_double(c));
    }
    int& total = bag[words[i]].count;
    if (c > INT_MAX - total) {
      stop("the total for word \"" + words[i] + "\" in " + where +
           " must be at most " + std::to_string(INT_MAX));
    }
    total = total + (int) c;
  }
  return bag;
}

//' Computes a TF-IDF weight vectors for a set of word bags.
//'
//' @param data the list containing the input word bags, one per class, each named by its
//' class. Two bags with the same name are an error, and so is a count that is negative or
//' not a whole number. Each bag must have equally long \code{words} and \code{counts}
//' columns. Counts for duplicate words are summed. A total above
//' \code{.Machine$integer.max} for any word in a bag is an error.
//' @useDynLib jmotif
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

    Rcpp::DataFrame df = (Rcpp::DataFrame) data[class_names[i]];
    for (const auto& entry : read_bag(df, "bag \"" + class_names[i] + "\"")) {
      std::vector<int>& row = counts[entry.first];
      if (row.empty()) {
        row.resize(class_names.size());
      }
      row[i] = entry.second.count;
    }
  }

  // count the amount on non-zero entries in this table
  int non_zero_entries = 0;
  for(std::map<std::string, std::vector<int> >::iterator it = counts.begin();
      it != counts.end(); ++it) {
    std::vector<int> e_counts = it->second;
    unsigned docs_with_word = 0;
    for(unsigned k=0; k<e_counts.size(); k++){
      if(e_counts[k] > 0){
        docs_with_word++;
      }
    }
    if(docs_with_word == e_counts.size()){
      continue;
    }else{
      non_zero_entries++;
    }
  }

  // RESULT: the words in tfidf table
  //
  std::vector<std::string> res_words(non_zero_entries);

  // RESULT: the tfidf coefficients data structure
  //
  std::map<std::string, NumericVector > tfidf;
  for(unsigned k=0;k<class_names.size();k++){
    std::string class_name_copy = class_names[k];
    NumericVector new_values(non_zero_entries);
    tfidf.insert(std::make_pair(class_name_copy, new_values));
  }

  int counter = 0;
  for(std::map<std::string, std::vector<int> >::iterator it = counts.begin();
      it != counts.end(); ++it) {
    // get the word and counts
    std::string e_key = it->first;
    std::vector<int> e_counts = it->second;

    // count docs which contain that word
    unsigned docs_with_word = 0;
    for(unsigned k=0; k<e_counts.size(); k++){
      if(e_counts[k] > 0){
        docs_with_word++;
      }
    }
    if(docs_with_word == e_counts.size()){
      continue;
    }

    // copy the word for the new key
    std::string word = e_key;
    res_words[counter] = word;

    // compute the tfidf for each of the elements
    for(unsigned k=0; k<e_counts.size(); k++){
      if(e_counts[k] != 0){
        double tf = log(1.0 + (double) e_counts[k]);
        double idf = log( (double) e_counts.size() / (double) docs_with_word);
        NumericVector vector = tfidf[class_names[k]];
        vector[counter] = tf * idf;
      }
    }

    counter++;
  }

  // build a data structure to return
  //
  Rcpp::List pre_res(class_names.size() + 1);

  // firs, all the words
  pre_res[0] = res_words;

  // second, all the counts
  for(unsigned k=0;k<class_names.size();k++){
    pre_res[1+k] = tfidf[class_names[k]];
  }

  // attach names to the resulting data structure
  CharacterVector df_names(class_names.size() + 1);
  df_names[0] = "words";
  for(unsigned k=0;k<class_names.size();k++){
    std::string class_name_copy = class_names[k];
    df_names[k+1] = class_name_copy;
  }

  tfidf.clear();

  // and return the results
  DataFrame df = Rcpp::DataFrame::create(pre_res, Rcpp::Named("stringsAsFactors")=false);

  // Set names after conversion so data.frame does not make class labels syntactic.
  df.names() = df_names;
  return df;
}

//' Computes the cosine similarity between a bag of words and a set of TF-IDF weight vectors.
//'
//' @param data the list containing a word-bag and the TF-IDF object. The bag must
//' have equally long \code{words} and \code{counts} columns. Counts must be finite,
//' non-negative whole numbers. Counts for duplicate words are summed. A total
//' above \code{.Machine$integer.max} for any word is an error. Each TF-IDF column
//' must have the same length as the model's words. Each word of the model must
//' occur only once, and must not be missing or marked as \code{"bytes"}.
//' Words outside the model contribute to the query norm.
//' @useDynLib jmotif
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

  DataFrame bag_df = (Rcpp::DataFrame) data["bag"];
  auto bag = read_bag(bag_df, "'bag'");

  // A plain list must keep its class names too.
  Rcpp::List tfidf = (Rcpp::List) data["tfidf"];
  SEXP words_sexp = tfidf["words"];
  if (!Rf_isString(words_sexp)) {
    throw Rcpp::not_compatible("Expecting a string vector: [type=%s; required=STRSXP].",
                               Rf_type2char(TYPEOF(words_sexp)));
  }
  Rcpp::CharacterVector words(words_sexp);
  const SEXP* wptr = RCPP_STRING_PTR(words);
  R_xlen_t n_words = words.size();
  for (R_xlen_t i = 0; i < n_words; i++) {
    if (wptr[i] == NA_STRING) {
      stop("the TF-IDF model holds a missing word in row " + std::to_string(i + 1) +
           "; model words must be unique strings");
    }
    // A word marked "bytes" is not text. It also makes Rf_any_duplicated below hash
    // every word by its address, so that a word repeated in two encodings is found in
    // some processes and missed in others.
    if (Rf_getCharCE(wptr[i]) == CE_BYTES) {
      stop("the TF-IDF model holds a word marked as bytes in row " + std::to_string(i + 1) +
           "; model words must be unique strings");
    }
  }
  R_xlen_t dup = Rf_any_duplicated(words, FALSE);
  if (dup > 0) {
    SEXP target = wptr[dup - 1];
    R_xlen_t first = 0;
    bool check_utf8 = (Rf_getCharCE(target) != CE_BYTES);
    std::string target_utf8 = check_utf8 ? Rf_translateCharUTF8(target) : "";
    for (R_xlen_t j = 0; j < dup - 1; j++) {
      SEXP candidate = wptr[j];
      if (candidate == target ||
          (check_utf8 && Rf_getCharCE(candidate) != CE_BYTES &&
           target_utf8 == Rf_translateCharUTF8(candidate))) {
        first = j + 1;
        break;
      }
    }
    std::string word = check_utf8 ? target_utf8 : std::string(CHAR(target));
    stop("the TF-IDF model holds word \"" + word + "\" in rows " +
         std::to_string(first) + " and " + std::to_string(dup) +
         "; model words must be unique");
  }
  std::vector<std::string> tfidf_classes = Rcpp::as< std::vector<std::string> > (tfidf.names());

  // Sum in model row order to preserve rounding, then add the remaining
  // words, which contribute to the norm but not the dot product.
  NumericVector wordbag_counts(n_words);
  double norm_a_squared = 0;
  // The bag is a std::map: its keys come in byte order, which is the order of strcmp,
  // since no key holds a NUL. bags_to_tfidf writes the model's words in that order. While
  // the model's words do not decrease, step through the bag beside them; from the first
  // word out of order, search the bag for each word. A matched entry is not stepped over,
  // so a repeated word meets it again and stops below.
  auto it = bag.begin();
  bool ordered = true;
  for (R_xlen_t i = 0; i < n_words; i++) {
    const char* key = CHAR(wptr[i]);
    if (ordered && i > 0 && std::strcmp(CHAR(wptr[i - 1]), key) > 0) {
      ordered = false;
    }
    if (ordered) {
      while (it != bag.end() && std::strcmp(it->first.c_str(), key) < 0) {
        ++it;
      }
    } else {
      it = bag.find(key);
    }
    if (it != bag.end() && std::strcmp(it->first.c_str(), key) == 0) {
      if (it->second.row > 0) {
        stop("the TF-IDF model holds word \"" + it->first + "\" in rows " +
             std::to_string(it->second.row) + " and " + std::to_string(i + 1) +
             "; model words must be unique");
      }
      it->second.row = i + 1;
      double a = it->second.count;
      wordbag_counts[i] = a;
      double aa = a * a;
      norm_a_squared = norm_a_squared + aa;
    }
  }
  for (const auto& entry : bag) {
    if (entry.second.row == 0) {
      double a = entry.second.count;
      double aa = a * a;
      norm_a_squared = norm_a_squared + aa;
    }
  }
  double norm_a = sqrt(norm_a_squared);

  // computing cosines
  NumericVector cosines(tfidf_classes.size()-1);
  std::vector<std::string> class_names(tfidf_classes.size()-1);
  for(unsigned i=1; i<tfidf_classes.size(); i++){

    std::string e_key = tfidf_classes[i];
    class_names[i-1] = e_key;

    NumericVector tfidf_values = tfidf[i];
    if (tfidf_values.size() != wordbag_counts.size()) {
      stop("the TF-IDF column \"" + e_key + "\" must have the same length as words");
    }
    double norm_b_squared = 0;
    double sum_a_dot_b = 0;
    for(int j=0;j<wordbag_counts.size();j++){
      double a = (double) wordbag_counts[j];
      double b = tfidf_values[j];
      // Products in their own statements, so clang does not fuse them into an FMA (see jmotif.h).
      double ab = a * b;
      double bb = b * b;
      sum_a_dot_b = sum_a_dot_b + ab;
      norm_b_squared = norm_b_squared + bb;
    }
    double norm_b = sqrt(norm_b_squared);
    if (norm_a == 0.0 || norm_b == 0.0) {
      cosines[i-1] = 0.0;
    } else {
      cosines[i-1] = sum_a_dot_b / (norm_a * norm_b);
    }
  }

  // make results
  return Rcpp::DataFrame::create(
    Named("classes") = class_names,
    Named("cosines") = cosines,
    Named("stringsAsFactors") = false
  );

}
