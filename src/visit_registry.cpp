#include <jmotif.h>
#include <cstdint>
#include <cmath>

// An index below range (1 <= range < 2^32), uniform: raw draws at or above the largest
// multiple of range that fits in 2^32 are rejected, so every residue is equally likely.
// A draw u with r = u % range lies in the block [u - r, u - r + range); the block is whole,
// and u kept, when u - r <= 2^32 - range (Java's Random.nextInt makes the same test). This
// rejects the same draws as comparing u with 2^32 - (2^32 mod range), with one division
// instead of two. Integer arithmetic only.
static uint32_t _uniform_below(std::mt19937& g, uint32_t range) {
  uint32_t u, r;
  do {
    u = (uint32_t) g();
    r = u % range;
  } while (u - r > 0u - range);
  return r;
}

// Fisher-Yates from the back: position i - 1 swaps with a uniform index in [0, i)
void _fisher_yates(int* first, size_t n, std::mt19937& g) {
  for (size_t i = n; i > 1; i--) {
    size_t j = _uniform_below(g, (uint32_t) i);
    std::swap(first[i - 1], first[j]);
  }
}

// Internal, for tests/testthat/test_visit_order.R: the permutation of 0..n-1 that
// _fisher_yates gives for a seed, and k draws of _uniform_below for one range.
// [[Rcpp::export(".fisher_yates_order")]]
IntegerVector fisher_yates_order(int seed, int n) {
  std::vector<int> v(n);
  for (int i = 0; i < n; i++) {
    v[i] = i;
  }
  std::mt19937 g((unsigned) seed);
  _fisher_yates(v.data(), v.size(), g);
  return wrap(v);
}

// [[Rcpp::export(".uniform_below_draws")]]
NumericVector uniform_below_draws(int seed, double range, int k) {
  // _uniform_below needs 1 <= range <= 2^32 - 1: 0, and 2^32 cast to uint32_t, divide by zero
  if (!(range >= 1 && range <= 4294967295.0 && range == std::floor(range))) {
    stop("'range' must be a whole number from 1 to 4294967295, got " + _format_double(range));
  }
  std::mt19937 g((unsigned) seed);
  NumericVector res(k);
  for (int i = 0; i < k; i++) {
    res[i] = (double) _uniform_below(g, (uint32_t) range);
  }
  return res;
}

// constructor
//
// ``seed`` makes the shuffled visit order -- and hence the early-abandoning
// search trajectory and its distance-call count -- reproducible. A negative
// seed (the default) keeps the historical std::random_device behavior (a fresh,
// nondeterministic order each run); seed >= 0 seeds the std::mt19937 engine.
// The shuffle is _fisher_yates over the engine's raw output, which the standard
// fixes, so the order depends on no implementation-defined algorithm. Up to 1.3.3 it was
// std::shuffle, whose algorithm libstdc++ (Linux) and libc++ (macOS) implement
// differently. The discord *result* is order-independent either way.
//
VisitRegistry::VisitRegistry( int capacity, int seed ) {

  indexes = std::vector<int>(capacity);
  registry = std::vector<bool>(capacity);

  for( int i = 0; i < capacity; i++ ) {
    indexes[i] = i;
  }

  std::mt19937 g;
  if (seed < 0) {
    std::random_device rd;
    g.seed(rd());
  } else {
    g.seed((unsigned) seed);
  }
  _fisher_yates(indexes.data(), indexes.size(), g);

  unvisited_count = capacity;
  size = capacity;

}

// destructor
//
VisitRegistry::~VisitRegistry() {
  registry = std::vector<bool>();
  indexes = std::vector<int>();
}

// gets next unvisited position... following the HOTSAX heuristics this need to be a random
// position, so we can abandon the search earlier, if possible
//
int VisitRegistry::getNextUnvisited(){
  int random_index = -1;
    do {
      if(indexes.size()<=0){
        return -1;
      }
      random_index = indexes.back();
      indexes.pop_back();
    } while ( registry[random_index] );
    return random_index;
}

// marks a position visited, takes care about the counter
//
void VisitRegistry::markVisited(int idx){
  if(idx>=0 && idx<(int) registry.size()){
    if(registry[idx]){
      return;
    }else{
      unvisited_count = unvisited_count - 1;
      registry[idx] = true;
    }
  }
}

// marks an interval as visited
//
void VisitRegistry::markVisited(int start, int end){
  for(int i=start; i<end; i++){
    if(i>=0 && i<(int) registry.size()){
      if(registry[i]){
        continue;
      }else{
        unvisited_count = unvisited_count - 1;
        registry[i] = true;
      }
    }
  }
}

// check if the position has been marked as visited
//
bool VisitRegistry::isVisited(int idx){
  if(idx>=0 && idx<(int) registry.size()){
    return(registry[idx]);
  }
  return false;
}
