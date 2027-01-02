#include <jmotif.h>

// .Call() takes the routines only as the objects RcppExports.R passes, not as strings
// that name them, as R-devel's check of native routine registration asks.
// [[Rcpp::init]]
void jmotif_force_symbols(DllInfo* dll) {
  R_forceSymbols(dll, TRUE);
}
