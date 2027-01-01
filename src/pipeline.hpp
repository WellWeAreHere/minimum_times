// The whole daily run, from fetching feeds to writing the site.
#pragma once
#include <string>

#include "config.hpp"
#include "model.hpp"

using namespace std;

namespace mt {

struct Options {
  string out_dir = "docs";
  string log_dir = "data/logs";
  string model_path = "data/model.json";  // keep/discard classifier
  string date;              // YYYY-MM-DD; empty = today in India
  bool use_ai = true;            // false = extractive summaries only
  int max_per_feed = 1000;       // upper limit per feed (each feed also has its own limit)
};

// Exit codes: 0 = published, 75 = every feed returned HTTP 503 (try again later), 1 = failed,
// 3 = published, but AI was requested and most summaries fell back (something is wrong).
int run_pipeline(const Options& options);

// ---- pieces exposed so they can be tested without the network ----

// Groups articles of one scope into events. Returns events whose `articles` index into `all`.
vector<Event> build_events(const vector<Article>& all, const string& scope);

// Drops events too similar to ones in earlier editions. Returns the ids dropped.
vector<string> drop_repeats(vector<PublishedEvent>& events,
                                      const vector<Edition>& previous, double threshold);

}  // namespace mt
