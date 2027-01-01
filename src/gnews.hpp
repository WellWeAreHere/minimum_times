// Google News links are wrappers around the real article. This finds the real link.
#pragma once
#include <optional>
#include <string>

using namespace std;

namespace mt {

// The id inside "https://news.google.com/rss/articles/<id>?oc=5", or "" if it is not such a link.
string gnews_article_id(const string& url);

// Old-style ids contain the publisher URL directly (base64). Works offline.
// Returns nothing for new-style ids that need a request to Google.
optional<string> gnews_decode_offline(const string& id);

// Tries the offline way first, then asks Google. `error` says what went wrong on failure.
optional<string> gnews_resolve(const string& url, string& error);

}  // namespace mt
