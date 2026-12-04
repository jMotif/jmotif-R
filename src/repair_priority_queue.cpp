#include <jmotif.h>

// Bucketed (count-indexed) priority queue for RePair digrams (Larsson-Moffat).
//
// buckets[f] holds every digram with frequency exactly f, ordered by the position of its
// leftmost occurrence in the current string. max_count is the highest non-empty bucket.
// The `nodes` map locates a digram by its string. Every frequency change is an
// O(log k) move between two buckets.

// ensure buckets[] can be indexed at `freq`
static inline void ensure_capacity(
    std::vector<std::set<repair_digram*, repair_digram_order>>& buckets, int freq) {
  if (freq >= (int) buckets.size()) {
    buckets.resize(freq + 1);
  }
}

// enqueue a new digram; throws if the key already exists (matches prior contract)
repair_digram* repair_priority_queue::enqueue(repair_digram* digram) {

  if (nodes.find(digram->digram) != nodes.end()) {
    throw std::range_error("Inadmissible value, key exists...");
    return nullptr;
  }

  int f = digram->freq;
  ensure_capacity(buckets, f);
  buckets[f].insert(digram);
  if (f > max_count) {
    max_count = f;
  }
  nodes.emplace(digram->digram, digram);
  return digram;
}

// update a digram's frequency and leftmost occurrence, moving it to the proper bucket;
// evict it if it occurs fewer than 2 times
repair_digram* repair_priority_queue::update_digram_frequency(
    std::string *digram_string, int new_value, int new_first) {

  std::unordered_map<std::string, repair_digram*>::iterator it = nodes.find(*digram_string);
  if (it == nodes.end()) {
    return nullptr;
  }
  repair_digram* digram = it->second;

  // trivial case
  if (new_value == digram->freq && new_first == digram->first) {
    return digram;
  }

  buckets[digram->freq].erase(digram);

  // a digram occurring < 2 times is no longer a replacement candidate -- evict it
  if (2 > new_value) {
    nodes.erase(it);
    return nullptr;
  }

  digram->freq = new_value;
  digram->first = new_first;
  ensure_capacity(buckets, new_value);
  buckets[new_value].insert(digram);
  if (new_value > max_count) {
    max_count = new_value;
  }
  return digram;
}

// pop the most frequent digram, the leftmost one among equally frequent digrams
repair_digram* repair_priority_queue::dequeue() {
  while (max_count > 0 &&
         (max_count >= (int) buckets.size() || buckets[max_count].empty())) {
    max_count--;
  }
  if (max_count <= 0) {
    return nullptr;
  }
  std::set<repair_digram*, repair_digram_order>::iterator head = buckets[max_count].begin();
  repair_digram* res = *head;
  buckets[max_count].erase(head);
  nodes.erase(res->digram);
  return res;
}

// is this digram currently in the queue?
bool repair_priority_queue::contains_digram(std::string *digram_string) {
  return nodes.find(*digram_string) != nodes.end();
}

// print the whole queue, highest frequency first (debug)
std::string repair_priority_queue::to_string() {
  std::stringstream res;
  for (int f = max_count; f >= 0; f--) {
    if (f >= (int) buckets.size()) continue;
    for (repair_digram* d : buckets[f]) {
      res << d->digram << " : " << d->freq << " @" << d->first << std::endl;
    }
  }
  return res.str();
}
