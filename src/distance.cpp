#include <jmotif.h>
//

//' Finds the Euclidean distance between points.
//'
//' @param seq1 the array 1.
//' @param seq2 the array 2.
//' stops and the NAN is returned.
//' @useDynLib jmotif
//' @export
// [[Rcpp::export]]
double euclidean_dist(NumericVector seq1, NumericVector seq2) {
  if(seq1.length() == seq2.length()){
    double res = 0.0;
    for(int i=0; i<seq1.length(); i++){
      double d = seq1[i] - seq2[i];
      // Product in its own statement, so clang does not fuse it into an FMA (see jmotif.h).
      double sq = d * d;
      res = res + sq;
    }
    return sqrt(res);
  } else {
    stop("arrays length are not equal");
    return std::numeric_limits<double>::quiet_NaN();
  }
}

// this a faster version for the internal use
//
double _euclidean_dist(std::vector<double>* seq1, std::vector<double>* seq2) {
  double res = 0;
  for(unsigned i=0; i<seq1->size(); i++){
    double d = seq1->at(i) - seq2->at(i);
    double sq = d * d;
    res = res + sq;
  }
  return sqrt(res);
}

// early-abandoned version for internal use (std::vector, no Rcpp conversion):
// accumulates the squared distance and bails out returning NaN as soon as it
// exceeds the running nearest-neighbour distance, so the caller's `dist <
// nnDistance` test naturally rejects abandoned candidates. upper_limit ==
// double::max() means "no limit yet" (the first comparison).
double _early_abandoned_dist(std::vector<double>* seq1, std::vector<double>* seq2,
                             double upper_limit) {
  double limit = upper_limit;
  if(limit != std::numeric_limits<double>::max()){
    limit = upper_limit * upper_limit;
  }
  double res = 0.0;
  for(unsigned i=0; i<seq1->size(); i++){
    double d = seq1->at(i) - seq2->at(i);
    double sq = d * d;
    res = res + sq;
    if(res > limit){
      return std::numeric_limits<double>::quiet_NaN();
    }
  }
  return sqrt(res);
}

//' Finds the Euclidean distance between points, if distance is above the threshold, abandons the computation
//' and returns NAN.
//'
//' @param seq1 the array 1.
//' @param seq2 the array 2.
//' @param upper_limit the max value after reaching which the distance computation
//' stops and the NAN is returned; a number >= 0 (\code{Inf} allowed). A negative value,
//' \code{NaN} or \code{NA} is an error.
//' @useDynLib jmotif
//' @export
// [[Rcpp::export]]
double early_abandoned_dist(NumericVector seq1, NumericVector seq2, double upper_limit) {
  // a negative limit was squared and worked as a positive one
  if (!(upper_limit >= 0)) {  // also false for NaN and NA
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%g", upper_limit);
    stop("'upper_limit' must be >= 0, got " +
         std::string(std::isnan(upper_limit) ? (R_IsNA(upper_limit) ? "NA" : "NaN") : buf));
  }
  if(seq1.length() == seq2.length()){

    double limit = upper_limit;
    if(limit != std::numeric_limits<double>::max()){
      limit = upper_limit * upper_limit;
    }
    double res = 0.0;
    for(int i=0; i<seq1.length(); i++){
      double d = seq1[i] - seq2[i];
      double sq = d * d;
      res = res + sq;
      //Rcout << "res: " <<res <<" limit: " << limit <<"\n";
      if(res > limit){
        return std::numeric_limits<double>::quiet_NaN();
      }
    }
    return sqrt(res);
  } else {
    stop("arrays length are not equal");
    return std::numeric_limits<double>::quiet_NaN();
  }
}
