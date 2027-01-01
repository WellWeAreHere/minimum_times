// The data types shared by every stage of the pipeline.
#pragma once
#include <ctime>
#include <string>
#include <vector>

using namespace std;

namespace mt {

// What happened when we tried to get the real article text.
enum class TextStatus {
  None,            // not tried yet
  FullExtraction,  // plenty of real article text
  ShortButValid,   // short, but real article text
  Blocked,         // paywall, bot check, HTTP error...
  Empty,           // page loaded but no usable article text
  Unresolved       // could not turn the Google News link into the publisher link
};

const char* status_name(TextStatus s);

// One story from one publisher.
struct Article {
  string scope;      // "national" or "international"
  string category;   // the feed it came from (politics, sports, ...)
  string title;      // headline with the " - Publisher" suffix removed
  string feed_link;  // the Google News wrapper link
  string url;        // real publisher URL (empty if we could not resolve it)
  string publisher;  // domain, e.g. "hindustantimes.com"
  time_t published = 0;
  int feed_rank = 0;      // position in its feed (0 = Google's top result)
  int feed_size = 20;     // how many items that feed had
  string group;      // articles with the same non-empty group are the same story (Google's own cluster)
  bool fetch = true;      // download this article's text? (related articles beyond a few are only counted)
  string text;       // extracted article text (empty unless has_text())
  TextStatus status = TextStatus::None;
  string reason;     // why extraction failed, for the log

  bool has_text() const {
    return status == TextStatus::FullExtraction || status == TextStatus::ShortButValid;
  }
};

// A real-world happening, made of one or more articles about it.
struct Event {
  string id, scope, category;
  vector<int> articles;  // indices into the global article list

  // Features used for grading (see score.cpp).
  int n_articles = 0;
  int n_publishers = 0;
  double avg_rank = 0;
  double age_hours = 0;
  time_t newest = 0;
  double coverage = 0, rank_score = 0, fresh_score = 0, score = 0;
  bool demoted = false;  // headline matched a DEMOTE_PHRASES entry
  double ai_score = 0;  // 1..10 from the AI, 0 if not scored; ranks the site
  double keep_prob = 0;  // from the classifier; decides what is published

  // Filled in only for events that make it into the edition.
  string summary, micro, extended;
  bool ai = false;

  bool published = false;
  string drop_reason;  // why it was not published (for the log)
};

struct SourceLink {
  string url, publisher;
};

// An event as stored in an edition file and shown on the site.
struct PublishedEvent {
  string id, scope, category;
  double score = 0;
  int n_publishers = 0, n_articles = 0;
  string timestamp;  // ISO 8601
  string summary, micro, extended;
  vector<SourceLink> sources;
  bool ai = false;
};

struct Edition {
  string date;  // YYYY-MM-DD
  vector<PublishedEvent> events;
};

}  // namespace mt
