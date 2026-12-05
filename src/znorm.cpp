#include <jmotif.h>

//' Z-normalizes a time series by subtracting its mean and dividing by the standard deviation.
//'
//' @param ts the input time series.
//' @param threshold the z-normalization threshold. When the population standard deviation of
//' the series is below this value, or is not a number (the series holds \code{NaN},
//' \code{NA} or an infinite value), the result is a vector of zeros, so noise below the
//' threshold is not amplified. SAX then maps every point to one letter: the middle one for an
//' odd alphabet, the one above the middle breakpoint for an even one. jmotif-sax (Java) does the
//' same. The threshold must be a finite number > 0: 0, a negative value, \code{Inf},
//' \code{NaN} or \code{NA} is an error (up to 1.3.3 they were accepted: at 0 or below a flat
//' series was divided by zero, and at \code{Inf} the series came back unchanged). Unlike the
//' SAX and discord functions,
//' \code{znorm} does not impute \code{NaN} and \code{NA}; see \code{\link{interpolate_nan}}.
//' @useDynLib jmotif
//' @export
//' @references Dina Goldin and Paris Kanellakis,
//' On similarity queries for time-series data: Constraint specification and implementation.
//' In Principles and Practice of Constraint Programming (CP 1995), pages 137-153. (1995)
//' @examples
//' x = seq(0, pi*4, 0.02)
//' y = sin(x) * 5 + rnorm(length(x))
//' plot(x, y, type="l", col="blue")
//' lines(x, znorm(y, 0.01), type="l", col="red")
// [[Rcpp::export]]
NumericVector znorm(NumericVector ts, double threshold = 0.01) {

  if (ts.size() == 0) stop("Input vector cannot be empty");
  _check_threshold(threshold, "threshold");

  std::vector<double> ts_std = as<std::vector<double>>(ts);
  std::vector<double> out = _znorm(ts_std, threshold);
  return wrap(out);
}

// Population standard deviation by the corrected two-pass formula of jmotif-sax's
// TSProcessor.stDev: var = (sum(d^2) - sum(d)^2 / n) / n with d = x - mean, clamped at 0.
// The sum(d)^2 / n term removes the rounding error of the mean; without it 100 copies
// of 1e13 + 0.1 get an SD of 0.0176 instead of 0. A NaN stays NaN.
double _stdev_pop(const double* x, int n, double mean) {
  double ss = 0.0;
  double sum_d = 0.0;
  for (int i = 0; i < n; i++) {
    double d = x[i] - mean;
    // Product in its own statement, so clang does not fuse it into an FMA (see jmotif.h).
    double sq = d * d;
    ss += sq;
    sum_d += d;
  }
  double var = (ss - sum_d * sum_d / n) / n;
  return std::sqrt(var < 0.0 ? 0.0 : var);
}

// Below the threshold, or with a NaN SD, the window maps to zeros, as in jmotif-sax.
// !(sd >= threshold) rather than sd < threshold, so that a NaN SD counts as below it.
// The threshold is not checked here: the exported callers check it once (_check_threshold).
std::vector<double> _znorm(const std::vector<double>& ts, double threshold) {
  std::vector<double> out;
  _znorm_slice(ts, 0, ts.size(), threshold, out);
  return out;
}

void _znorm_slice(const std::vector<double>& ts, int start, int end,
                  double threshold, std::vector<double>& out) {
  int len = end - start;
  out.resize(len);

  double sum = 0.0;
  for (int i = start; i < end; i++) {
    sum += ts[i];
  }
  double mean = sum / len;
  double stdev = _stdev_pop(ts.data() + start, len, mean);

  if (!(stdev >= threshold)) {
    std::fill(out.begin(), out.end(), 0.0);
    return;
  }

  for (int i = start; i < end; i++) {
    out[i - start] = (ts[i] - mean) / stdev;
  }
}
