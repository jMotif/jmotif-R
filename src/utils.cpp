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
// window (SD 0) passed the SD test and was divided by zero.
void _check_threshold(double threshold, const char* name) {
  if (threshold > 0) {  // false for NaN and NA
    return;
  }
  std::string got;
  if (R_IsNA(threshold)) {
    got = "NA";
  } else if (std::isnan(threshold)) {
    got = "NaN";
  } else if (std::isinf(threshold)) {
    got = "-Inf";  // as R prints it; +Inf passed the check above
  } else {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%g", threshold);
    got = buf;
  }
  stop("'" + std::string(name) + "' must be > 0, got " + got);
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

// subseries extraction, more performant way...
//
std::vector<double> _subseries(std::vector<double> *ts, int start, int end) {
  std::vector<double>::const_iterator first = ts->begin() + start;
  std::vector<double>::const_iterator last = ts->begin() + end;
  std::vector<double> res(first, last);
  return res;
}
