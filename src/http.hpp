// Downloading things over HTTP(S) with libcurl.
#pragma once
#include <string>
#include <vector>

using namespace std;

namespace mt {

struct HttpResponse {
  long status = 0;           // 0 means the request itself failed (see error)
  string body;
  string final_url;     // after redirects
  string content_type;
  string error;
  bool ok() const { return status >= 200 && status < 300; }
};

struct HttpOptions {
  int timeout_seconds = 15;
  vector<string> headers;  // each like "Accept: text/html"
  size_t max_bytes = 6 * 1024 * 1024;
};

// Call once at program start and once at the end.
void http_global_init();
void http_global_cleanup();

HttpResponse http_get(const string& url, const HttpOptions& opt = {});
HttpResponse http_post(const string& url, const string& body,
                       const HttpOptions& opt = {});

}  // namespace mt
