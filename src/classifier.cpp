#include "classifier.hpp"

#include <cmath>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <vector>

namespace mt {

namespace {

// Must split words exactly as the training script does: runs of [a-z0-9] after lowercasing.
// (util's tokenize() also drops stopwords and stems, so it cannot be used here.)
std::vector<std::string> model_words(const std::string& text) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : text) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      cur.push_back(c);
    } else if (!cur.empty()) {
      out.push_back(cur);
      cur.clear();
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

}  // namespace

bool Classifier::load(const std::string& path, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "cannot open " + path;
    return false;
  }
  try {
    const auto j = nlohmann::json::parse(in);
    bias_ = j.at("bias").get<double>();
    const auto& numeric = j.at("numeric");
    w_publishers_ = numeric.at("log_publishers").get<double>();
    w_rank_ = numeric.at("rank_score").get<double>();
    w_fresh_ = numeric.at("fresh_score").get<double>();
    terms_.clear();
    for (const auto& [term, v] : j.at("terms").items())
      terms_[term] = {v.at(0).get<double>(), v.at(1).get<double>()};
  } catch (const nlohmann::json::exception& ex) {
    error = path + ": " + ex.what();
    return false;
  }
  return true;
}

double Classifier::keep_probability(const std::string& headline, const Event& e) const {
  // Count the known single words and word pairs (ordered map: same sum order every run).
  const auto words = model_words(headline);
  std::map<std::string, int> counts;
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (terms_.count(words[i])) ++counts[words[i]];
    if (i + 1 < words.size()) {
      const std::string pair = words[i] + " " + words[i + 1];
      if (terms_.count(pair)) ++counts[pair];
    }
  }
  // TF-IDF with 1 + log(count), scaled to unit length, then the weighted sum.
  double sum = 0, norm = 0;
  for (const auto& [term, n] : counts) {
    const Term& t = terms_.at(term);
    const double value = (1.0 + std::log(n)) * t.idf;
    sum += value * t.weight;
    norm += value * value;
  }
  double z = bias_ + (norm > 0 ? sum / std::sqrt(norm) : 0.0);
  z += w_publishers_ * std::log1p(e.n_publishers) + w_rank_ * e.rank_score + w_fresh_ * e.fresh_score;
  return 1.0 / (1.0 + std::exp(-z));
}

}  // namespace mt
