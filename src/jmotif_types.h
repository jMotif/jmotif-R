// Rcpp::compileAttributes() includes src/jmotif_types.h at the top of RcppExports.cpp. The
// exported functions need jmotif.h there: find_discords_rra takes a grammar_arg, and the
// fp-contract pragmas of jmotif.h then apply to that file too.
#include "jmotif.h"
