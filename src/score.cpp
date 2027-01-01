#include "score.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "config.hpp"
#include "util.hpp"

using namespace std;

namespace mt {

namespace {

// Category words as stems, so they match tokenize() output.
const map<string, set<string>>& keyword_stems() {
  static const auto stems = [] {
    map<string, set<string>> out;
    for (const auto& [category, words] : cfg::CATEGORY_KEYWORDS)
      for (const auto& w : words)
        for (const auto& t : tokenize(w)) out[category].insert(t);
    return out;
  }();
  return stems;
}

}  // namespace

string assign_category(const Event& e, const vector<Article>& all) {
  map<string, double> points;
  set<string> title_tokens;
  for (int i : e.articles) {
    // One vote per article from the feed it came from. The World feed is not a category, so it
    // gives no vote: its stories are sorted by headline keywords alone.
    if (all[i].category != "world") points[all[i].category] += 1.0;
    if (all[i].text.empty()) continue;  // an article without text: its headline is not used
    for (const auto& t : tokenize(all[i].title)) title_tokens.insert(t);
  }
  for (const auto& [category, stems] : keyword_stems()) {
    int hits = 0;
    for (const auto& t : title_tokens) hits += static_cast<int>(stems.count(t));
    points[category] += cfg::KEYWORD_WEIGHT * hits;
  }
  string best;
  double best_points = -1;
  // Walk in the fixed category order so ties are decided the same way every run.
  for (const auto& c : cfg::CATEGORIES) {
    auto it = points.find(c);
    if (it != points.end() && it->second > best_points) {
      best = c;
      best_points = it->second;
    }
  }
  return best.empty() ? "politics" : best;  // world news with no keyword hit: most likely politics
}

void score_event(Event& e, const vector<Article>& all, time_t now) {
  set<string> publishers;
  double rank_sum = 0, rank_fraction_sum = 0;
  time_t newest = 0;
  for (int i : e.articles) {
    const Article& a = all[i];
    publishers.insert(a.publisher.empty() ? a.feed_link : to_lower(a.publisher));
    rank_sum += a.feed_rank;
    rank_fraction_sum += static_cast<double>(a.feed_rank) / max(1, a.feed_size);
    newest = max(newest, a.published);
  }
  e.n_articles = static_cast<int>(e.articles.size());
  e.n_publishers = static_cast<int>(publishers.size());
  e.avg_rank = e.n_articles ? rank_sum / e.n_articles : 0;
  e.newest = newest;
  e.age_hours = newest ? max(0.0, difftime(now, newest) / 3600.0) : 48.0;

  e.coverage = min(1.0, log(1.0 + e.n_publishers) / log(1.0 + cfg::COVERAGE_SATURATION));
  e.rank_score = e.n_articles ? max(0.0, 1.0 - rank_fraction_sum / e.n_articles) : 0.0;
  e.fresh_score = exp(-e.age_hours / cfg::FRESH_DECAY_HOURS);
  e.score = cfg::W_COVERAGE * e.coverage + cfg::W_RANK * e.rank_score + cfg::W_FRESH * e.fresh_score;

  // Local or off-topic kinds of story (e.g. school sports results) count for less.
  e.demoted = false;
  for (int i : e.articles) {
    if (all[i].text.empty()) continue;
    const string title = to_lower(all[i].title);
    for (const auto& phrase : cfg::DEMOTE_PHRASES)
      if (title.find(phrase) != string::npos) e.demoted = true;
  }
  if (e.demoted) e.score *= cfg::DEMOTE_FACTOR;
}

}  // namespace mt
