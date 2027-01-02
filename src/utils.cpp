#include <jmotif.h>
//

static void _check_not_na(int value, const char* name);

//' Extracts a subseries.
//'
//' @param ts the input timeseries (0-based, left inclusive).
//' A factor, a matrix of other than one column or an array of three or more dimensions is
//' an error.
//' @param start the interval start.
//' @param end the interval end.
//' @export
//' @examples
//' y = c(-1, -2, -1, 0, 2, 1, 1, 0)
//' subseries(y, 0, 3)
// [[Rcpp::export]]
NumericVector subseries(NumericVector ts, int start, int end) {
  _check_series(ts, "ts");
  _check_not_na(start, "start");
  _check_not_na(end, "end");
  if (start < 0 || start > end || end > ts.length()) {
    stop("'start' and 'end' must satisfy 0 <= start <= end <= length(ts) (" +
         std::to_string(ts.length()) + "), got start " + std::to_string(start) + ", end " +
         std::to_string(end));
  }

  NumericVector res(end-start);
  for (int i=start; i<end; i++) {
    res[i-start] = ts[i];
  }
  return res;
}

// A series is a vector. A factor would be read as its codes and a matrix as its columns
// joined end to end; NumericVector keeps the class and the dimensions, so both show here.
void _check_series(SEXP x, const char* name) {
  if (Rf_inherits(x, "factor")) {
    stop("'%s' must be a numeric vector, not a factor", name);
  }
  SEXP dim = Rf_getAttrib(x, R_DimSymbol);
  int rank = Rf_length(dim);
  if (rank == 2 && INTEGER(dim)[1] != 1) {
    stop("'%s' must be one series, not a matrix with %d columns", name, INTEGER(dim)[1]);
  }
  if (rank > 2) {
    stop("'%s' must be one series, not an array with %d dimensions", name, rank);
  }
}

// Argument checks for the exported functions that slide a window over a
// series. Without them a window longer than the series wraps the unsigned loop
// bounds and reads past the end of the buffer.
// Rcpp converts an NA to INT_MIN (NA_INTEGER) when it fills an int argument.
static void _check_not_na(int value, const char* name) {
  if (value == NA_INTEGER) {
    stop("'" + std::string(name) + "' must not be NA");
  }
}

void _check_discords_num(int discords_num) {
  _check_not_na(discords_num, "discords_num");
  if (discords_num < 1) {
    stop("'discords_num' must be at least 1, got " + std::to_string(discords_num));
  }
}

// Every exported function that takes a z-normalization threshold calls this once,
// before any work. The per-window helpers (_znorm, _znorm_slice, _sax_via_window and
// the RRA span z-normalization in rra.cpp) do not check again. At 0 or below, a flat
// window (SD 0) passed the SD test and was divided by zero; at Inf every window maps
// to zeros.
void _check_threshold(double threshold, const char* name) {
  if (threshold > 0 && std::isfinite(threshold)) {  // false for NaN, NA and Inf
    return;
  }
  stop("'" + std::string(name) + "' must be finite and > 0, got " + _format_double(threshold));
}

std::string _format_double(double value) {
  if (R_IsNA(value)) {
    return "NA";
  }
  if (std::isnan(value)) {
    return "NaN";
  }
  if (std::isinf(value)) {
    return value > 0 ? "Inf" : "-Inf";  // %g gives "inf"
  }
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%g", value);
  return buf;
}

// Stops unless `value` is one of `allowed`: one string, not NA. `must` starts the message.
static void _check_one_of(CharacterVector value, const std::vector<std::string>& allowed,
                          const std::string& must) {
  std::string got;
  if (value.size() != 1) {
    got = "a vector of length " + std::to_string(value.size());
  } else if (CharacterVector::is_na(value[0])) {
    got = "NA";
  } else {
    std::string s = Rcpp::as<std::string>(value[0]);
    if (std::find(allowed.begin(), allowed.end(), s) != allowed.end()) {
      return;
    }
    got = "\"" + s + "\"";
  }
  stop(must + ", got " + got);
}

// Every exported function that takes a numerosity reduction strategy calls this once,
// before any work. Any other value used to mean "none" without a warning.
void _check_nr_strategy(CharacterVector nr_strategy) {
  _check_one_of(nr_strategy, {"none", "exact", "mindist"},
                "'nr_strategy' must be one of \"none\", \"exact\" or \"mindist\"");
}

// find_discords_rra and series_to_grammar call this once each, through series_grammar(),
// after their other argument checks, with the argument as the caller gave it (grammar_arg).
void _check_grammar(SEXP grammar) {
  const std::string must = "'grammar' must be one of \"repair\" or \"sequitur\"";
  // a logical goes on, so that a plain NA is reported as NA
  if (TYPEOF(grammar) != STRSXP && TYPEOF(grammar) != LGLSXP) {
    stop(must + ", got an object of type " + Rf_type2char(TYPEOF(grammar)));
  }
  _check_one_of(grammar, {"repair", "sequitur"}, must);
}

// Window starts and PAA offsets use int. Check before narrowing the length.
static void _check_series_length(R_xlen_t series_length) {
  if (series_length > INT_MAX) {
    stop("series length must be at most " + std::to_string(INT_MAX) + ", got " +
         std::to_string(series_length));
  }
}

void _check_window(R_xlen_t series_length, int w_size) {
  _check_series_length(series_length);
  _check_not_na(w_size, "w_size");
  if (w_size < 1 || w_size > series_length) {
    stop("'w_size' must be between 1 and the series length (" +
         std::to_string(series_length) + "), got " + std::to_string(w_size));
  }
}

void _check_window_sax(R_xlen_t series_length, int w_size, int paa_size, int a_size) {
  _check_window(series_length, w_size);
  _check_not_na(paa_size, "paa_size");
  _check_not_na(a_size, "a_size");
  if (paa_size < 1 || paa_size > w_size) {
    stop("'paa_size' must be between 1 and 'w_size' (" + std::to_string(w_size) +
         "), got " + std::to_string(paa_size));
  }
  _check_alphabet_size(a_size);
}

// An infinite value in a raw series is an error, in jmotif-sax (Java) and saxpy too, with
// the same message; the index counts from 1 here and from 0 there. where is appended to
// the message (" in row 2 of 'data'"). NaN and NA pass.
static void _stop_infinite(double value, size_t i, const std::string& where) {
  stop("series must be finite, got " + std::string(value > 0 ? "Inf" : "-Inf") +
       " at index " + std::to_string(i + 1) + where);
}

void _check_finite(const std::vector<double>& ts, const std::string& where) {
  for (size_t i = 0; i < ts.size(); i++) {
    if (std::isinf(ts[i])) {
      _stop_infinite(ts[i], i, where);
    }
  }
}

// argument checks for sax_by_chunking(), worded as in _check_window_sax()
void _check_chunking(R_xlen_t series_length, int paa_size, int a_size) {
  _check_series_length(series_length);
  _check_not_na(paa_size, "paa_size");
  _check_not_na(a_size, "a_size");
  if (paa_size < 1 || paa_size > series_length) {
    stop("'paa_size' must be between 1 and the series length (" +
         std::to_string(series_length) + "), got " + std::to_string(paa_size));
  }
  _check_alphabet_size(a_size);
}

// Internal, for tests/testthat/test_long_series.R: compact sequences exercise
// the length guards directly and leave the six vector call sites untested.
// [[Rcpp::export(".series_length_probe")]]
void series_length_probe(SEXP x, std::string method) {
  R_xlen_t n = Rf_xlength(x);
  if (method == "window") {
    _check_window(n, 4);
  } else if (method == "sax") {
    _check_window_sax(n, 4, 2, 3);
  } else if (method == "chunking") {
    _check_chunking(n, 2, 3);
  } else {
    stop("unknown length check: " + method);
  }
}

void _check_alphabet_size(int a_size) {
  _check_not_na(a_size, "a_size");
  if (a_size < 2 || a_size > 20) {
    stop("'a_size' must be between 2 and 20, got " + std::to_string(a_size));
  }
}

// Linear interpolation of NaN and NA, the rule jmotif-sax (Java) and saxpy share, so
// that the three agree bit for bit. An infinite value is rejected first (_check_finite).
// Each run of NaN between valid values at i0 and i1 gets
// x[k] = x[i0] + (x[i1] - x[i0]) * (k - i0) / (i1 - i0), evaluated in that order in
// double precision; leading NaN take the first valid value and trailing NaN the last.
// When the difference x[i1] - x[i0] or the product with (k - i0) overflows, the filled
// value is infinite and raises the _check_finite message with that position; each filled
// value is checked, and the order of operations stays as above even where the exact value
// is finite (c(0, NA, NA, NA, 1.5e308): 1.5e308 * 2 overflows at index 3; the same
// vector as in jmotif-sax#55). An empty series is returned as it is.
std::vector<double> _interpolate_nan(const std::vector<double>& ts, const std::string& label,
                                     const std::string& where) {
  _check_finite(ts, where);
  std::vector<double> x(ts);
  int n = x.size();
  int first = 0;
  while (first < n && std::isnan(x[first])) {
    first++;
  }
  if (first == n) {
    if (n == 0) {
      return x;
    }
    stop(label + " holds only NaN or NA, so there is no value to impute from");
  }
  for (int k = 0; k < first; k++) {
    x[k] = x[first];
  }
  int i0 = first;  // the last valid position so far
  for (int k = first + 1; k < n; k++) {
    if (!std::isnan(x[k])) {
      i0 = k;
      continue;
    }
    int i1 = k;
    while (i1 < n && std::isnan(x[i1])) {
      i1++;
    }
    if (i1 == n) {
      for (int j = k; j < n; j++) {
        x[j] = x[i0];
      }
      break;
    }
    double diff = x[i1] - x[i0];
    double span = (double) (i1 - i0);
    for (int j = k; j < i1; j++) {
      // the product in its own statement, so no compiler fuses it (see jmotif.h)
      double prod = diff * (double) (j - i0);
      double step = prod / span;
      x[j] = x[i0] + step;
      if (std::isinf(x[j])) {
        _stop_infinite(x[j], j, where);
      }
    }
    i0 = i1;
    k = i1;
  }
  return x;
}

//' Imputes NaN and NA in a time series by linear interpolation.
//'
//' These functions apply it to the series they are given: \code{sax_via_window},
//' \code{sax_by_chunking}, \code{series_to_wordbag}, \code{manyseries_to_wordbag},
//' \code{classify_manyseries}, \code{series_to_grammar}, \code{find_discords_brute_force},
//' \code{find_discords_hotsax}, \code{find_discords_rra}, \code{series_to_string} and
//' \code{series_to_chars}. jmotif-sax
//' 2.1.0 (Java) and saxpy 2.2.0 apply the same rule and give the same values, bit for bit.
//'
//' A run of \code{NaN} or \code{NA} between valid values at positions \code{i0} and
//' \code{i1} is filled with \code{x[k] = x[i0] + (x[i1] - x[i0]) * (k - i0) / (i1 - i0)}.
//' Values before the first valid value take that value; values after the last valid value
//' take that value. The input vector is not modified.
//'
//' An infinite value is an error, raised before any imputation: \code{c(1, Inf, NA)} stops
//' with \code{series must be finite, got Inf at index 2} (\code{-Inf} for a negative one;
//' the index counts from 1 and names the first infinite value). Every function above
//' raises the same error; jmotif-sax and saxpy give the same message with the index
//' counted from 0. A gap whose interpolation overflows raises the same error, with the
//' index of the first filled value that is infinite: in \code{c(1.7e308, NA, -1.7e308)} the
//' difference \code{x[i1] - x[i0]} overflows, and the call stops with
//' \code{series must be finite, got -Inf at index 2}. The product with \code{k - i0} can
//' overflow too, before the division: \code{c(0, NA, NA, NA, 1.5e308)} stops with
//' \code{got Inf at index 3}, though the exact value there is 7.5e307.
//'
//' @param ts the input time series.
//' A factor, a matrix of other than one column or an array of three or more dimensions is
//' an error.
//' @return the series with \code{NaN} and \code{NA} replaced. A series that holds only
//' \code{NaN} or \code{NA} is an error, and so is a series with an infinite value or a
//' gap whose filled values overflow.
//' @export
//' @examples
//' interpolate_nan(c(NA, 1, NA, NA, 4, NaN))
// [[Rcpp::export]]
NumericVector interpolate_nan(NumericVector ts) {
  _check_series(ts, "ts");
  return wrap(_interpolate_nan(as<std::vector<double>>(ts), "'ts'"));
}
