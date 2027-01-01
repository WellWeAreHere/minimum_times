// Getting the readable article text out of an HTML page.
#pragma once
#include <string>

#include "model.hpp"

using namespace std;

namespace mt {

struct Extracted {
  string text;
  TextStatus status = TextStatus::Empty;
  string reason;
};

// Pure function (no network): given the page HTML, returns the article text and how good it is.
Extracted extract_article(const string& html);

// Downloads the page and extracts it. Fills `a.text`, `a.status`, `a.reason`.
void fetch_article_text(Article& a);

}  // namespace mt
