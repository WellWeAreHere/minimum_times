// The keep/discard classifier: a logistic regression trained on hand-labelled headlines. It runs
// entirely here (no AI service): word weights and a bias are read from data/model.json.
#pragma once
#include <string>
#include <unordered_map>

#include "model.hpp"

namespace mt {

class Classifier {
 public:
  // False (with the reason in `error`) if the file is missing or unreadable.
  bool load(const std::string& path, std::string& error);

  // Probability (0..1) that an event is worth publishing. Needs score_event() to have run.
  double keep_probability(const std::string& headline, const Event& e) const;

 private:
  struct Term {
    double idf = 0, weight = 0;
  };
  std::unordered_map<std::string, Term> terms_;
  double bias_ = 0, w_publishers_ = 0, w_rank_ = 0, w_fresh_ = 0;
};

}  // namespace mt
