// Writing the three summaries for an event.
//
// This is the ONLY place AI is used, and its output is checked by plain rules before use.
// If there is no API key, the call fails, or a check fails, we fall back to extractive
// summaries: real sentences copied from the articles (so nothing can be invented).
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "model.hpp"

using namespace std;

namespace mt {

struct Summary {
  string summary, micro, extended;
  bool ai = false;
};

// Plain-rule checks on AI output. Returns "" if fine, otherwise the reason it was rejected.
string check_summary(const Summary& s, const string& source_text);

// True when every number in `summary` also appears in `source_text` (commas ignored).
bool numbers_supported(const string& summary, const string& source_text);

// Copies real sentences out of the event's articles. Never fails.
Summary summarize_extractive(const Event& e, const vector<Article>& all);

// Asks the AI model. Empty optional on any failure (reason in `error`).
optional<Summary> summarize_ai(const Event& e, const vector<Article>& all,
                                    const string& api_key, const string& model,
                                    string& error);

// AI when a key is given, extractive otherwise or on failure.
Summary summarize(const Event& e, const vector<Article>& all, const string& api_key,
                  const string& model);

// Reads {"scores":[{"id":0,"score":7}, ...]} into one score (1..10) per story; 0 = none given.
vector<int> parse_scores(const string& content, size_t count);

// Asks the AI to score a batch of summarized events. All zeros on failure (reason in `error`).
vector<int> score_ai(const vector<const Event*>& batch, const string& api_key, const string& model,
                     string& error);

}  // namespace mt
