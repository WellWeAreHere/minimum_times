// Reading an RSS feed.
#pragma once
#include <string>
#include <vector>

using namespace std;

namespace mt {

// One of the other outlets' articles about the same story (Google lists up to ~5 per item).
struct RssRelated {
  string title, link, source_name;
};

struct RssItem {
  string title;
  string link;
  string pub_date;
  string source_name;  // Google News <source>Publisher</source>
  string source_url;   // Google News <source url="https://publisher.com">
  vector<RssRelated> related;  // same story from other outlets (from the description)
};

// Returns an empty list if the XML cannot be parsed.
vector<RssItem> parse_rss(const string& xml, int max_items);

}  // namespace mt
