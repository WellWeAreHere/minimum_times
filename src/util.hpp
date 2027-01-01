// Small helpers: strings, URLs, dates, base64, running work on several threads.
#pragma once
#include <atomic>
#include <cstddef>
#include <ctime>
#include <exception>
#include <string>
#include <thread>
#include <vector>

using namespace std;

namespace mt {

// ---- strings ----
string to_lower(string s);
string trim(const string& s);
string collapse_ws(const string& s);          // runs of whitespace -> one space
vector<string> split_words(const string& s);
int word_count(const string& s);
string limit_words(const string& s, int max_words);
string html_escape(const string& s);
string html_unescape(const string& s);   // &amp; &lt; &gt; &quot; &#39; &#NNN; &nbsp;
bool starts_with(const string& s, const string& prefix);
bool ends_with(const string& s, const string& suffix);
bool contains(const string& s, const string& part);
vector<string> split_sentences(const string& text);

// Lowercase words for similarity: no stopwords, no 1-2 letter words (numbers of 2+ digits are kept).
vector<string> tokenize(const string& text);

// ---- URLs ----
string host_of(const string& url);            // "https://www.a.com/x" -> "a.com"
bool is_http_url(const string& url);
string url_encode(const string& s);
string base64url_decode(const string& s);     // tolerant of missing padding
string strip_publisher_suffix(const string& title);  // "Headline - The Hindu" -> "Headline"

// ---- time (all UTC unless noted) ----
time_t parse_rfc822(const string& s);          // "Wed, 05 Nov 2026 10:00:00 GMT"; 0 on failure
string format_iso(time_t t);                   // "2026-11-05T10:00:00Z"
string today_ist();                                 // YYYY-MM-DD in India time
string format_date_long(const string& ymd);    // "Thursday, 5 November 2026"
bool valid_date(const string& ymd);

// ---- environment files ----
// Reads KEY=VALUE lines (# comments, optional quotes, optional "export ") and sets each one as an
// environment variable unless it is already set. Returns how many were set; 0 if the file is missing.
int load_env_file(const string& path);

// ---- threads ----
// Runs fn(0..n-1) on up to `threads` threads. An exception in one call is swallowed (the
// caller's fn should record its own failures).
template <class F>
void parallel_for(size_t n, size_t threads, F fn) {
  atomic<size_t> next{0};
  vector<thread> pool;
  size_t count = threads < n ? threads : n;
  for (size_t t = 0; t < count; ++t) {
    pool.emplace_back([&] {
      for (;;) {
        size_t i = next.fetch_add(1);
        if (i >= n) break;
        try {
          fn(i);
        } catch (const exception&) {
        }
      }
    });
  }
  for (auto& th : pool) th.join();
}

}  // namespace mt
