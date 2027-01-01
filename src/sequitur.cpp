// Sequitur grammar inference.
//
// A port of jmotif-gi's Sequitur (Java, net.seninp.gi.sequitur, https://github.com/jMotif/GI):
// Eibe Frank's Java port of Craig Nevill-Manning's Sequitur, adapted for jMotif by Manfred
// Lerner and Pavel Senin. The Java sources carry this notice:
//
//   This class is part of a Java port of Craig Nevill-Manning's Sequitur algorithm.
//   Copyright (C) 1997 Eibe Frank
//
//   This program is free software; you can redistribute it and/or modify it under the
//   terms of the GNU General Public License as published by the Free Software
//   Foundation; either version 2 of the License, or (at your option) any later version.
//
// jmotif uses it under version 2 of the License.
//
// For the same tokens the port gives the grammar of jmotif-gi 2.2.0: the same rules, rule
// numbers and occurrences. Like jmotif-gi, it does not index the digram at the right-hand
// end of a rule's body spliced into another rule, and when a digram of a run such as
// "a a a" leaves the index it does not index the overlapping one. A grammar can therefore
// hold a digram twice.
#include <jmotif.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

// As in jmotif-gi's GIUtils.checkTokens: ASCII digits after an optional plus sign, six or
// more of them once the leading zeros are skipped.
bool is_integer_of_100000_or_more(const std::string& token) {
  size_t i = token[0] == '+' ? 1 : 0;
  if (token.find_first_not_of("0123456789", i) != std::string::npos) {
    return false;
  }
  i = std::min(token.find_first_not_of('0', i), token.size());
  return token.size() - i >= 6;
}

// Keep rule names such as "R1" unambiguous. Reject "$", backslashes and large
// integers too so both grammars agree with jmotif-gi (GIUtils.checkTokens).
void check_token(const std::string& token, size_t position) {
  const char* reason = nullptr;
  if (token.find('R') != std::string::npos) {
    reason = "contains R";
  } else if (token.find_first_of("$\\") != std::string::npos) {
    reason = "contains $ or \\";
  } else if (is_integer_of_100000_or_more(token)) {
    reason = "is an integer of 100000 or more";
  }
  if (reason != nullptr) {
    stop("'str' token \"" + token + "\" at position " + std::to_string(position) + " " +
         reason + ": jmotif-gi reserves such tokens for rule names");
  }
}

// The grammar under construction. A symbol is a row of three parallel arrays; rows are
// never reused, so a row names one symbol for the whole inference.
//   sym_        a terminal: its token id, 0 .. n_terminals_ - 1; a non-terminal of rule r:
//               n_terminals_ + r; the guard of rule r: -1 - r
//   nxt_, prv_  the links of a rule's body, a ring closed by the rule's guard
//   count_      per rule, the number of non-terminals that name it
//   guard_      per rule, the row of its guard
//   index_      a digram, as the values of its two symbols, -> the row where it starts
// Rules are numbered in creation order here (jmotif-gi's ruleIndex): R0 is rule 0 and row 0
// is its guard. rules() gives them the numbers jmotif-gi reports.
class sequitur {
public:
  sequitur(size_t n_tokens, int n_terminals) : n_terminals_(n_terminals), last_(0) {
    // a starting size: the rows can reach the bound in _str_to_sequitur_grammar
    sym_.reserve(3 * n_tokens + 1);
    nxt_.reserve(3 * n_tokens + 1);
    prv_.reserve(3 * n_tokens + 1);
    index_.reserve(n_tokens);
    add(-1, 0, 0);
    count_.push_back(0);
    guard_.push_back(0);
  }

  // Appends a token to R0 and does what jmotif-gi's check(), match() and substitute() do
  // then. Those recurse; this is a loop, because every digram that can match is the last
  // one of R0: a non-terminal that replaces the end of R0 is the new end of R0, and the
  // digrams around the non-terminal that replaces the earlier occurrence hold a symbol
  // that did not exist before.
  void append(int token) {
    int cur = last_;
    last_ = add(token, 0, cur);
    nxt_[cur] = last_;
    while (cur != 0) {  // at row 0 the digram would start with R0's guard
      const int a = sym_[cur];
      const int b = sym_[last_];
      auto it = index_.find(key(a, b));
      if (it == index_.end()) {
        index_.emplace(key(a, b), cur);
        break;
      }
      const int found = it->second;
      const int second = nxt_[found];
      if (second == cur) {
        break;  // "x x x": the two digrams overlap
      }
      const int before = prv_[found];
      const int after = nxt_[second];
      int rule;
      if (sym_[before] < 0 && sym_[after] < 0) {
        rule = -1 - sym_[before];  // the earlier digram is the whole body of a rule
      } else {
        // a new rule: its body is a copy of the digram, and the copy takes the digram's
        // place in the index. The index changes below, so `it` is not used after that.
        rule = (int) count_.size();
        const int g = add(-1 - rule, 0, 0);
        const int first = add(a, g + 2, g);
        add(b, g, first);
        nxt_[g] = first;
        prv_[g] = first + 1;
        guard_.push_back(g);
        count_.push_back(1);
        it->second = first;
        // a non-terminal replaces the earlier digram
        const int nt = add(n_terminals_ + rule, after, before);
        if (sym_[before] >= 0) {
          forget(sym_[before], a, before);
          index_[key(sym_[before], sym_[nt])] = before;
        }
        if (sym_[after] >= 0) {
          forget(b, sym_[after], second);
          index_[key(sym_[nt], sym_[after])] = nt;
        }
        nxt_[before] = nt;
        prv_[after] = nt;
      }
      // a non-terminal replaces the digram at the end of R0. A copy made above names what
      // the earlier digram named, so only this digram changes the counts.
      const int p = prv_[cur];
      if (sym_[p] >= 0) {
        forget(sym_[p], a, p);
      }
      if (a >= n_terminals_) {
        --count_[a - n_terminals_];
      }
      if (b >= n_terminals_) {
        --count_[b - n_terminals_];
      }
      ++count_[rule];
      last_ = add(n_terminals_ + rule, 0, p);
      nxt_[p] = last_;
      cur = p;
      matched_.push_back(rule);
    }
    // Rule utility for the rules matched above, last match first, as the Java's recursion
    // returns: where the first symbol of a rule is the only non-terminal of another rule,
    // that rule's body takes its place. As in jmotif-gi, only the first symbol is tested
    // and the digram at the right-hand end of the spliced body is not indexed.
    while (!matched_.empty()) {
      const int g = guard_[matched_.back()];
      matched_.pop_back();
      const int f = nxt_[g];
      const int r = sym_[f] - n_terminals_;
      if (r >= 0 && count_[r] == 1) {
        const int first = nxt_[guard_[r]];
        const int end = prv_[guard_[r]];
        const int right = nxt_[f];
        nxt_[g] = first;
        prv_[first] = g;
        nxt_[end] = right;
        prv_[right] = end;
      }
    }
  }

  // The grammar as jmotif-gi reports it (SAXRule.toGrammarRulesData), in the form of
  // _str_to_repair_grammar. names holds the distinct tokens by id, tokens the input as
  // ids, str the input.
  std::unordered_map<int, rule_record> rules(const std::vector<std::string>& names,
      const std::vector<int>& tokens, const std::string& str) const {
    // Rule numbers: breadth first from R0, a rule taking the next number where a rule
    // numbered before it first names it. A body holds token ids, and -1 - number for a
    // rule.
    std::vector<int> number(count_.size(), -1);
    std::vector<int> order(1, 0);
    std::vector<std::vector<int>> body;
    number[0] = 0;
    for (size_t r = 0; r < order.size(); ++r) {
      body.emplace_back();
      for (int i = nxt_[guard_[order[r]]]; sym_[i] >= 0; i = nxt_[i]) {
        int s = sym_[i];
        if (s >= n_terminals_) {
          int& q = number[s - n_terminals_];
          if (q < 0) {
            q = (int) order.size();
            order.push_back(s - n_terminals_);
          }
          s = -1 - q;
        }
        body[r].push_back(s);
      }
    }

    // A walk of R0's parse tree in pre-order records the token position of every copy of
    // every rule, in ascending order, and the number of tokens of each rule.
    struct frame {
      int rule;
      size_t at;
      int start;
    };
    std::vector<std::vector<int>> occurrences(body.size());
    std::vector<int> length(body.size(), 0);
    std::vector<frame> walk(1, frame{0, 0, 0});
    int pos = 0;
    while (!walk.empty()) {
      frame& f = walk.back();
      if (f.at == body[f.rule].size()) {
        length[f.rule] = pos - f.start;
        walk.pop_back();
        continue;
      }
      const int s = body[f.rule][f.at++];
      if (s < 0) {
        occurrences[-1 - s].push_back(pos);
        walk.push_back(frame{-1 - s, 0, pos});
      } else {
        ++pos;
      }
    }

    std::unordered_map<int, rule_record> res;
    for (size_t r = 0; r < body.size(); ++r) {
      rule_record rec;
      rec.rule_id = (int) r;
      for (size_t j = 0; j < body[r].size(); ++j) {
        const int s = body[r][j];
        rec.rule_string += j > 0 ? " " : "";
        rec.rule_string += s < 0 ? "R" + std::to_string(-1 - s) : names[s];
      }
      if (r == 0) {
        // R0 as _str_to_repair_grammar reports it
        rec.expanded_rule_string = str + " ";
        rec.rule_occurrences.push_back(-1);
        rec.rule_intervals.push_back(std::make_pair(0, (int) tokens.size()));
      } else {
        for (int j = 0; j < length[r]; ++j) {
          rec.expanded_rule_string += j > 0 ? " " : "";
          rec.expanded_rule_string += names[tokens[occurrences[r][0] + j]];
        }
        for (int o : occurrences[r]) {
          rec.rule_intervals.push_back(std::make_pair(o, o + length[r] - 1));
        }
        rec.rule_occurrences = std::move(occurrences[r]);
      }
      res.emplace((int) r, std::move(rec));
    }
    return res;
  }

private:
  int n_terminals_;
  int last_;  // the last symbol of R0
  std::vector<int> sym_, nxt_, prv_;
  std::vector<int> count_, guard_;
  std::unordered_map<std::uint64_t, int> index_;
  std::vector<int> matched_;  // the rules of one append()'s matches

  static std::uint64_t key(int a, int b) {
    return ((std::uint64_t) (std::uint32_t) a << 32) | (std::uint32_t) b;
  }

  int add(int s, int next, int prev) {
    sym_.push_back(s);
    nxt_.push_back(next);
    prv_.push_back(prev);
    return (int) sym_.size() - 1;
  }

  // removes the digram (a, b) from the index if the indexed one starts at row i
  void forget(int a, int b, int i) {
    auto it = index_.find(key(a, b));
    if (it != index_.end() && it->second == i) {
      index_.erase(it);
    }
  }
};

} // namespace

// Check the entire input before either algorithm starts. RRA supplies its own SAX words.
std::string _grammar_input(CharacterVector str) {
  if (str.size() == 1 && CharacterVector::is_na(str[0])) {
    stop("'str' must not be NA");
  }
  std::string s = Rcpp::as<std::string>(str);
  // Check spacing first. The offset in a multibyte string counts bytes.
  bool lowercase = true;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] >= 'a' && s[i] <= 'z') continue;
    if (s[i] != ' ') lowercase = false;
    if (s[i] == ' ' && (i == 0 || s[i - 1] == ' ' || i + 1 == s.size())) {
      stop("'str' has an unexpected space at byte position " + std::to_string(i));
    }
  }
  // A token of the letters a to z breaks none of check_token's rules.
  if (lowercase) return s;
  size_t position = 0;
  size_t start = 0;
  while (start < s.size()) {
    size_t end = std::min(s.find(' ', start), s.size());
    check_token(s.substr(start, end - start), position++);
    start = end + 1;
  }
  return s;
}

std::unordered_map<int, rule_record> _str_to_sequitur_grammar(std::string s) {
  // Tokens have one space between them. Assign ids in order of first appearance.
  std::vector<std::string> names;
  std::vector<int> tokens;
  std::unordered_map<std::string, int> ids;
  size_t start = 0;
  size_t end;
  do {
    end = std::min(s.find(' ', start), s.size());
    const std::string token = s.substr(start, end - start);
    auto it = ids.find(token);
    if (it == ids.end()) {
      it = ids.emplace(token, (int) names.size()).first;
      names.push_back(token);
    }
    tokens.push_back(it->second);
    start = end + 1;
  } while (end < s.size());

  // Rows are ints. A token takes one row and a match at most five; there are fewer
  // matches than tokens.
  const size_t max_tokens = std::numeric_limits<int>::max() / 6;
  if (tokens.size() > max_tokens) {
    stop("'str' must hold at most " + std::to_string(max_tokens) + " tokens, got " +
         std::to_string(tokens.size()));
  }

  sequitur grammar(tokens.size(), (int) names.size());
  for (int token : tokens) {
    grammar.append(token);
  }
  return grammar.rules(names, tokens, s);
}

//' Runs Sequitur on a string.
//'
//' The grammar is the one jmotif-gi 2.2.0 (Java) infers from the same tokens, in the form
//' of \code{\link{str_to_repair_grammar}}. Two things differ from a RePair grammar. Rules
//' are numbered breadth first from R0: R1 is the first rule R0 names, and a rule can name a
//' rule with a higher number. The right-hand side of a rule can hold more than two
//' tokens.
//'
//' The grammar expands to the input. As in jmotif-gi, and unlike the Sequitur of the
//' reference below, it can hold the same digram twice and, on rare inputs, a rule that is
//' named once.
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
//'   \item{rule_string}{the right-hand side: tokens and rule names, such as "a R2 d R2"}
//'   \item{expanded_rule_string}{the right-hand side with every rule name expanded to
//'     terminals}
//'   \item{rule_interval_starts}{the 0-based token positions in the input where the rule
//'     occurs, inside other rules included, in ascending order; -1 for R0}
//'   \item{rule_interval_ends}{the positions of the last token of each occurrence}
//' }
//' @useDynLib jmotif
//' @export
//' @references C.G. Nevill-Manning and I.H. Witten. Identifying hierarchical structure in
//' sequences: a linear-time algorithm. Journal of Artificial Intelligence Research 7, 1997.
//' @examples
//' str_to_sequitur_grammar("abc abc cba cba bac xxx abc abc cba cba bac")
// [[Rcpp::export]]
Rcpp::List str_to_sequitur_grammar(CharacterVector str) {
  std::unordered_map<int, rule_record> rules =
    _str_to_sequitur_grammar(_grammar_input(str));
  return _rules_to_list(rules);
}
