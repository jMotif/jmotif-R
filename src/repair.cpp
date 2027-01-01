#include <jmotif.h>

#include <string>
#include <sstream>

std::unordered_map<int, rule_record> _str_to_repair_grammar(std::string s) {

  // define the objects we are working with
  std::string delimiter = " ";
  s.append(delimiter);

  int str_length = _count_spaces(&s);

  // Arena owning every working object (symbols/records/guards/rules/digrams/pq-nodes).
  // Declared FIRST so it is destroyed LAST -- after `res` is built -- freeing the lot on
  // every exit path. Replaces the previous never-freed `new` allocations. The returned
  // rule_record values in the returned map are owned by the map (by value).
  repair_pool pool;

  // the grammar keeper
  std::map<int, repair_rule*> grammar;

  // the input string as a vector...
  // this will get transformed into the final R0 eventually
  std::vector<repair_symbol_record*> r0; // this is the R0 tokens sequence
  r0.reserve(str_length);

  // the digrams table
  std::unordered_map<std::string, std::vector<int>> digram_table;

  // tokenizer variables and counters
  std::stringstream ss_input(s);
  std::string old_token;
  std::string token;
  int token_counter = 0;
  while (std::getline(ss_input, token, ' ')) {

    // create the symbol
    repair_symbol* rs = pool.new_symbol( token, token_counter );
    // wrap the symbol into the record
    repair_symbol_record* rec = pool.new_record( rs );
    r0.emplace_back( rec ); // and place into the work string

    if(token_counter > 0){ // if symbol has been already added, work out digrams

      // create the digram
      std::string digram_str = old_token + " " + token;

      // save the digram occurrence
      if (digram_table.find(digram_str) == digram_table.end()){
        std::vector<int> occurrences;
        occurrences.push_back(token_counter - 1);
        digram_table.insert(std::make_pair(digram_str, occurrences));
      }else{
        digram_table[digram_str].push_back(token_counter - 1);
      }

      r0[token_counter - 1]->next = rec;
      rec->prev = r0[token_counter - 1];
    } // if digram needs to be created

    old_token = token;
    token_counter++;
  }

  // populate the priority queue and the index -> digram record map
  //
  // Each occurrence list is kept in string order: the lists start sorted, substitution
  // goes left to right, and new occurrences are appended in that order. So front() is the
  // leftmost occurrence, which the queue uses to break ties between equally frequent
  // digrams; the order of this loop does not matter.
  repair_priority_queue digram_queue;
  for(std::unordered_map<std::string, std::vector<int>>::iterator it = digram_table.begin();
      it != digram_table.end(); ++it) {
    if(it->second.size() > 1) {
      repair_digram* digram = pool.new_digram( it->first, it->second.size(), it->second.front() );
      digram_queue.enqueue(digram);
    }
  }

  /// the main loop begins...
  //  1.0 pop the digram from the queue
  //  2.0 process it by creating a rule and substituting occurrences
  //  3.0. go to #1
  //
  repair_digram* entry = digram_queue.dequeue();
  while (entry != nullptr) {

    // first, get all the digram's occurrences
    std::deque<int> occurrences;

    // the digram entry from the master table
    std::unordered_map<std::string, std::vector<int>>::iterator it =
      digram_table.find(entry->digram);

    for (auto i = it->second.begin(); i != it->second.end(); ++i) {
      occurrences.push_back(*i);
    }

    // work on the NEW RULE construction
    repair_symbol_record* first_symbol = r0[it->second[0]];
    repair_symbol_record* second_symbol = first_symbol->next; // make sure we don't use an index

    repair_rule* r = pool.new_rule();
    r->id = grammar.size() + 1;
    r->first = first_symbol->payload; // first string
    r->second = second_symbol->payload; // second string

    // figure out the rule's expanded string
    std::stringstream ss;
    if(r->first->is_guard()){ // in case the symbol is a guard
      repair_guard* ptr = static_cast<repair_guard*>( r->first );
      ss << ptr->get_expanded_string();
    } else {
      repair_symbol* ptr = r->first;
      ss << ptr->to_string();
    }
    ss << " ";
    if(r->second->is_guard()){ // in case the symbol is a guard
      repair_guard* ptr = static_cast<repair_guard*>( r->second );
      ss << ptr->get_expanded_string();
    } else {
      repair_symbol* ptr = r->second;
      ss << ptr->to_string();
    }
    r->expanded_rule_string = ss.str();
    grammar.insert(std::pair<int, repair_rule*>(r->id, r)); // voila

    // we keep track of all newly created digrams
    std::unordered_set<std::string> new_digrams;

    // digram occurrences processing, left to right as in Java GI's NewRepair: in a run
    // such as 'a a a' the leftmost pair becomes the rule and the overlapping one is dropped
    while(!occurrences.empty()){

      // secure the current index
      int occ = occurrences.front();
      occurrences.pop_front();

      // save the positions we work with
      repair_symbol_record* curr_sym = r0[occ];
      repair_symbol_record* next_sym = curr_sym->next;
      repair_symbol* old_first = curr_sym->payload;

      // make up a guard for the rule
      repair_guard* guard = pool.new_guard(r, occ);
      r->occurrences.push_back(occ);

      // alter the R0 by placing the guard...
      curr_sym->payload = guard;

      // and fixing the OLE NEXT symbol link
      repair_symbol_record* next_not_null = next_sym->next;
      curr_sym->next = next_not_null;
      if( nullptr != next_not_null ){
        next_not_null->prev = curr_sym;
      }

      // the symbol before the digram; its next link is curr_sym already
      repair_symbol_record* prev_not_null = curr_sym->prev;

      // ### now need to fix the OLE left digram
      // ###
      if(occ > 0 && nullptr!=prev_not_null){

        std::string ole_left_digram = prev_not_null->payload->to_string() + " "
        + old_first->to_string();

        std::unordered_map<std::string, std::vector<int>>::iterator it =
          digram_table.find(ole_left_digram);

        // clean up the specific index in the occurrences array
        it->second.erase(std::remove(it->second.begin(), it->second.end(),
                   prev_not_null->payload->str_index), it->second.end());

        int new_freq = it->second.size();

        // take a look if the digram is actually the one we work with...
        if (0 == ole_left_digram.compare(entry->digram)) {
          occurrences.erase(std::remove(occurrences.begin(), occurrences.end(),
                       prev_not_null->payload->str_index), occurrences.end());
        }
        digram_queue.update_digram_frequency(&ole_left_digram, new_freq,
                                             it->second.empty() ? -1 : it->second.front());

        // if it was the last entry...
        if (0 == new_freq) {
          digram_table.erase(ole_left_digram);
          new_digrams.erase(ole_left_digram);
        }

        // and place the new digram entry
        std::string new_left_digram = prev_not_null->payload->to_string() + " " + r->get_rule_string();
        // save the digram occurrence
        if (digram_table.find(new_left_digram) == digram_table.end()){
          std::vector<int> occurrences;
          occurrences.push_back(prev_not_null->payload->str_index);
          digram_table.insert(std::make_pair(new_left_digram, occurrences));
        }else{
          digram_table[new_left_digram].push_back(prev_not_null->payload->str_index);
        }

        new_digrams.emplace(new_left_digram);
      }

      // ### now need to fix the OLE RIGHT digram
      // ###
      if(occ < (int) r0.size() - 2 && nullptr != next_not_null){

        std::string ole_right_digram = next_sym->payload->to_string() + " "
        + next_not_null->payload->to_string();

        std::unordered_map<std::string, std::vector<int>>::iterator it =
          digram_table.find(ole_right_digram);

        int new_freq = it->second.size() - 1;

        // clean up the specific index in the occurrences array
        it->second.erase(std::remove(it->second.begin(), it->second.end(),
                      next_sym->payload->str_index), it->second.end());

        // take a look if the digram is actually the one we work with...
        if (0 == ole_right_digram.compare(entry->digram)) {
          occurrences.erase(std::remove(occurrences.begin(), occurrences.end(),
                       next_sym->payload->str_index), occurrences.end());
        }
        digram_queue.update_digram_frequency(&ole_right_digram, new_freq,
                                             it->second.empty() ? -1 : it->second.front());

        // if it was the last entry...
        if (0 == new_freq) {
          digram_table.erase(ole_right_digram);
          new_digrams.erase(ole_right_digram);
        }

        // and place the new digram entry
        std::string new_right_digram = r->get_rule_string() + " " + next_not_null->payload->to_string();
        // save the digram occurrence
        if (digram_table.find(new_right_digram) == digram_table.end()){
          std::vector<int> occurrences;
          occurrences.push_back(curr_sym->payload->str_index);
          digram_table.insert(std::make_pair(new_right_digram, occurrences));
        }else{
          digram_table[new_right_digram].push_back(curr_sym->payload->str_index);
        }

        new_digrams.emplace(new_right_digram);

      }

    }
    // clean up the digram we have worked with ...
    //
    digram_table.erase(entry->digram);

    // update the priority queue with new digrams ...
    //
    for (std::string st : new_digrams) {
      if(digram_table[st].size() > 1){
        if(digram_queue.contains_digram(&st)){
          digram_queue.update_digram_frequency(&st, digram_table[st].size(),
                                               digram_table[st].front());
        } else {
          repair_digram* digram = pool.new_digram( st, digram_table[st].size(),
                                                   digram_table[st].front() );
          digram_queue.enqueue(digram);
        }
      }
    }

    entry = digram_queue.dequeue();

  }

  // make up the R0
  std::stringstream ss;
  repair_symbol_record* ptr = r0[0];
  while(ptr != nullptr) {
    ss << ptr->payload->payload;
    ptr = ptr->next;
    if(ptr != nullptr){  ss << " "; }
  };

  // make results (by-value map: no heap-allocated rule_record pointers to leak)
  std::unordered_map<int, rule_record> res;

  // the R0
  rule_record rec0;
  rec0.rule_id = 0;
  rec0.rule_string = ss.str();
  rec0.expanded_rule_string = s;
  rec0.rule_occurrences.push_back(-1);
  res.emplace(0, rec0);

  // the rest of the grammar
  for(std::map<int, repair_rule*>::iterator it = grammar.begin();
      it != grammar.end(); ++it) {
    rule_record rr;
    rr.rule_id = it->first;
    // the right-hand side: two terminals or rule names, such as "abc abc" or "R1 cba"
    rr.rule_string = it->second->first->to_string() + " " + it->second->second->to_string();
    rr.expanded_rule_string = it->second->expanded_rule_string;
    rr.rule_occurrences = it->second->occurrences;
    res.emplace(it->first, rr);
  }

  return res;
}

// A grammar as the list that str_to_repair_grammar and str_to_sequitur_grammar return: one
// element per rule, in ascending rule id. With spans, each rule also has span_starts and
// span_ends, as series_to_grammar returns them.
Rcpp::List _rules_to_list(std::unordered_map<int, rule_record>& rules, bool spans) {

  // one names vector serves every rule
  Rcpp::CharacterVector names = Rcpp::CharacterVector::create("rule_name", "rule_string",
    "expanded_rule_string", "rule_interval_starts", "rule_interval_ends");
  if (spans) {
    names.push_back("span_starts");
    names.push_back("span_ends");
  }
  Rcpp::List res(rules.size());

  for(unsigned i = 0; i < rules.size(); ++i) {

    rule_record& rr = rules.find(i)->second;

    Rcpp::NumericVector rule_interval_starts(
      rr.rule_occurrences.begin(), rr.rule_occurrences.end());
    Rcpp::NumericVector rule_interval_ends =
      rule_interval_starts + _count_spaces(&rr.expanded_rule_string);

    Rcpp::List rule(names.size());
    rule[0] = "R" + std::to_string(rr.rule_id);
    rule[1] = rr.rule_string;
    rule[2] = rr.expanded_rule_string;
    rule[3] = rule_interval_starts;
    rule[4] = rule_interval_ends;
    if (spans) {
      Rcpp::IntegerVector starts(rr.spans.size()), ends(rr.spans.size());
      for (size_t j = 0; j < rr.spans.size(); ++j) {
        starts[j] = rr.spans[j].first;
        ends[j] = rr.spans[j].second;
      }
      rule[5] = starts;
      rule[6] = ends;
    }
    rule.names() = names;
    res[i] = rule;

  }

  return res;

}

//' Runs the repair on a string.
//'
//' @param str the input string, with a single space between tokens. The empty
//' string gives just R0. A leading, trailing or repeated space is an error at
//' that space's 0-based byte position. jmotif-gi 2.2.0 skips such spaces.
//' A token containing "R", "$" or a backslash, or an integer of 100000 or more,
//' is an error because jmotif-gi reserves such tokens for rule names. The error
//' names the token and its 0-based token position.
//' @return A list with one element per grammar rule, R0 first. Each element is a list:
//' \describe{
//'   \item{rule_name}{the rule's name, "R0", "R1", ...}
//'   \item{rule_string}{the right-hand side: for R0 the compressed input, for any other rule
//'     two tokens, terminals or rule names, such as "abc abc" or "R1 cba"}
//'   \item{expanded_rule_string}{the right-hand side with every rule name expanded to
//'     terminals}
//'   \item{rule_interval_starts}{the 0-based token positions in the input where the rule
//'     occurs; -1 for R0}
//'   \item{rule_interval_ends}{the positions of the last token of each occurrence}
//' }
//' @useDynLib jmotif
//' @export
//' @references  N.J. Larsson and A. Moffat. Offline dictionary-based compression.
//' In Data Compression Conference, 1999.
//' @examples
//' str_to_repair_grammar("abc abc cba cba bac xxx abc abc cba cba bac")
// [[Rcpp::export]]
Rcpp::List str_to_repair_grammar(CharacterVector str){

  std::string s = _grammar_input(str);

  // run the c++ implementation
  std::unordered_map<int, rule_record> rules = _str_to_repair_grammar(s);

  return _rules_to_list(rules);

}
