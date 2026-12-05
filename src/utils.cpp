#include <jmotif.h>
//

//' Extracts a subseries.
//'
//' @param ts the input timeseries (0-based, left inclusive).
//' @param start the interval start.
//' @param end the interval end.
//' @useDynLib jmotif
//' @export
//' @examples
//' y = c(-1, -2, -1, 0, 2, 1, 1, 0)
//' subseries(y, 0, 3)
// [[Rcpp::export]]
NumericVector subseries(NumericVector ts, int start, int end) {
  if(start<0 || end>ts.length()){
    stop("provided start and stop indexes are invalid.");
  }

  NumericVector res(end-start);
  for (int i=start; i<end; i++) {
    res[i-start] = ts[i];
  }
  return res;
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
  std::string got;
  if (R_IsNA(threshold)) {
    got = "NA";
  } else if (std::isnan(threshold)) {
    got = "NaN";
  } else if (std::isinf(threshold)) {
    got = threshold > 0 ? "Inf" : "-Inf";  // as R prints them
  } else {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%g", threshold);
    got = buf;
  }
  stop("'" + std::string(name) + "' must be finite and > 0, got " + got);
}

void _check_window(int series_length, int w_size) {
  _check_not_na(w_size, "w_size");
  if (w_size < 1 || w_size > series_length) {
    stop("'w_size' must be between 1 and the series length (" +
         std::to_string(series_length) + "), got " + std::to_string(w_size));
  }
}

void _check_window_sax(int series_length, int w_size, int paa_size, int a_size) {
  _check_window(series_length, w_size);
  _check_not_na(paa_size, "paa_size");
  _check_not_na(a_size, "a_size");
  if (paa_size < 1 || paa_size > w_size) {
    stop("'paa_size' must be between 1 and 'w_size' (" + std::to_string(w_size) +
         "), got " + std::to_string(paa_size));
  }
  if (a_size < 2 || a_size > 20) {
    stop("'a_size' must be between 2 and 20, got " + std::to_string(a_size));
  }
}

// Linear interpolation of NaN and NA, the rule jmotif-sax (Java) and saxpy share, so
// that the three agree bit for bit. Each run of NaN between valid values at i0 and i1
// gets x[k] = x[i0] + (x[i1] - x[i0]) * (k - i0) / (i1 - i0), evaluated in that order
// in double precision; leading NaN take the first valid value and trailing NaN the
// last. Inf is a valid value. An empty series is returned as it is.
std::vector<double> _interpolate_nan(const std::vector<double>& ts, const std::string& label) {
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
    }
    i0 = i1;
    k = i1;
  }
  return x;
}

//' Imputes NaN and NA in a time series by linear interpolation.
//'
//' Every function that takes a raw series (\code{sax_via_window}, \code{sax_by_chunking},
//' \code{series_to_wordbag}, \code{manyseries_to_wordbag}, \code{find_discords_brute_force},
//' \code{find_discords_hotsax} and \code{find_discords_rra}) applies this to its input
//' before any other work. jmotif-sax (Java) and saxpy apply the same rule and give the same
//' values, bit for bit.
//'
//' A run of \code{NaN} or \code{NA} between valid values at positions \code{i0} and
//' \code{i1} is filled with \code{x[k] = x[i0] + (x[i1] - x[i0]) * (k - i0) / (i1 - i0)}.
//' Values before the first valid value take that value; values after the last valid value
//' take that value. \code{Inf} and \code{-Inf} are valid values and are kept. The input
//' vector is not modified.
//'
//' @param ts the input time series.
//' @return the series with \code{NaN} and \code{NA} replaced. A series that holds only
//' \code{NaN} or \code{NA} is an error.
//' @useDynLib jmotif
//' @export
//' @examples
//' interpolate_nan(c(NA, 1, NA, NA, 4, NaN))
// [[Rcpp::export]]
NumericVector interpolate_nan(NumericVector ts) {
  return wrap(_interpolate_nan(as<std::vector<double>>(ts), "'ts'"));
}

// subseries extraction, more performant way...
//
std::vector<double> _subseries(std::vector<double> *ts, int start, int end) {
  std::vector<double>::const_iterator first = ts->begin() + start;
  std::vector<double>::const_iterator last = ts->begin() + end;
  std::vector<double> res(first, last);
  return res;
}
