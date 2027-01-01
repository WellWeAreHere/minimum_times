#include "pipeline.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <nlohmann/json.hpp>
#include <set>
#include <thread>

#include "classifier.hpp"
#include "cluster.hpp"
#include "extract.hpp"
#include "http.hpp"
#include "render.hpp"
#include "rss.hpp"
#include "score.hpp"
#include "summarize.hpp"
#include "util.hpp"

using namespace std;

namespace fs = filesystem;
using nlohmann::json;

namespace mt {

namespace {

constexpr int kMaxRelatedPerStory = 5;      // outlets read from Google's cluster, besides the main one
constexpr int kFetchedRelatedPerStory = 2;  // of those, how many get their text downloaded

struct FeedResult {
  cfg::Feed feed;
  vector<Article> articles;
  long status = 0;
  string error;
};

FeedResult fetch_feed(const cfg::Feed& feed, int feed_index, int cap) {
  const int max_items = min(feed.max_items, cap);
  FeedResult result;
  result.feed = feed;
  HttpOptions opt;
  opt.timeout_seconds = 30;
  opt.headers = {"Accept: application/rss+xml, application/xml, text/xml;q=0.9"};

  for (int attempt = 1; attempt <= 2; ++attempt) {
    HttpResponse r = http_get(feed.url, opt);
    result.status = r.status;
    if (!r.ok()) {
      result.error = r.status ? "HTTP " + to_string(r.status) : r.error;
    } else {
      auto items = parse_rss(r.body, max_items);
      if (items.empty()) {
        result.error = "empty or unreadable feed";
      } else {
        int rank = 0;
        for (const auto& item : items) {
          Article a;
          a.scope = feed.scope;
          a.category = feed.category;
          a.title = strip_publisher_suffix(item.title);
          a.feed_link = item.link;
          a.publisher = item.source_name.empty() ? host_of(item.source_url) : item.source_name;
          a.published = parse_rfc822(item.pub_date);
          a.feed_rank = rank;
          a.feed_size = static_cast<int>(items.size());
          a.group = to_string(feed_index) + ":" + to_string(rank);
          const Article primary = a;
          result.articles.push_back(move(a));

          // The same story as reported by other outlets, straight from Google's own grouping.
          // They share the story's rank, time and group. Only the first few get their text
          // downloaded; the rest still count as extra outlets covering the story.
          int related_index = 0;
          for (const auto& rel : item.related) {
            if (related_index >= kMaxRelatedPerStory) break;
            Article r = primary;
            r.title = strip_publisher_suffix(rel.title);
            r.feed_link = rel.link;
            r.publisher = rel.source_name;
            r.fetch = related_index < kFetchedRelatedPerStory;
            ++related_index;
            result.articles.push_back(move(r));
          }
          ++rank;
        }
        result.error.clear();
        return result;
      }
    }
    if (attempt == 1) this_thread::sleep_for(chrono::seconds(2));
  }
  return result;
}

string env_or(const char* name, const string& fallback) {
  const char* v = getenv(name);
  return v && *v ? v : fallback;
}

string event_headline(const Event& e, const vector<Article>& all) {
  // The best-ranked article that has text; headlines of articles without text are not used.
  const Article* best = &all[e.articles.front()];
  for (int i : e.articles) {
    const Article& a = all[i];
    if (a.text.empty()) continue;
    if (best->text.empty() || a.feed_rank < best->feed_rank) best = &a;
  }
  return best->title;
}

PublishedEvent to_published(const Event& e, const vector<Article>& all) {
  PublishedEvent pe;
  pe.id = e.id;
  pe.scope = e.scope;
  pe.category = e.category;
  pe.score = round(e.score * 1000) / 1000;
  pe.n_publishers = e.n_publishers;
  pe.n_articles = e.n_articles;
  pe.timestamp = e.newest ? format_iso(e.newest) : "";
  pe.summary = e.summary;
  pe.micro = e.micro;
  pe.extended = e.extended;
  pe.ai = e.ai;
  set<string> seen_publishers;
  for (int i : e.articles) {
    const Article& a = all[i];
    if (a.url.empty() || !seen_publishers.insert(to_lower(a.publisher)).second) continue;
    if (pe.sources.size() < 6) pe.sources.push_back({a.url, a.publisher});
  }
  return pe;
}

}  // namespace

vector<Event> build_events(const vector<Article>& all, const string& scope) {
  // Only article text is compared. Articles without any (blocked, empty or never downloaded) take
  // no part in the comparison: they follow their Google group and still count as outlets.
  vector<int> idx, textless;
  for (int i = 0; i < static_cast<int>(all.size()); ++i)
    if (all[i].scope == scope) (all[i].text.empty() ? textless : idx).push_back(i);

  vector<vector<string>> docs;
  for (int i : idx) docs.push_back(tokenize(all[i].text));
  TfIdf model;
  model.fit(docs);
  vector<SparseVec> vecs;
  for (const auto& doc : docs) vecs.push_back(model.transform(doc));

  const size_t n = idx.size();
  vector<vector<double>> sim(n, vector<double>(n, 0.0));
  for (size_t a = 0; a < n; ++a)
    for (size_t b = a + 1; b < n; ++b)
      sim[a][b] = sim[b][a] =
          (!all[idx[a]].group.empty() && all[idx[a]].group == all[idx[b]].group)
              ? 1.0  // Google already says these are the same story
              : cosine(vecs[a], vecs[b]);

  vector<Event> events;
  map<string, size_t> event_of_group;
  auto add = [&](int article, size_t event) {
    events[event].articles.push_back(article);
    if (!all[article].group.empty()) event_of_group.emplace(all[article].group, event);
  };
  auto new_event = [&] {
    Event e;
    e.scope = scope;
    events.push_back(move(e));
    return events.size() - 1;
  };
  if (n) {
    for (const auto& cluster : cluster_average_link(sim, cfg::CLUSTER_THRESHOLD)) {
      const size_t event = new_event();
      for (int g : cluster) add(idx[g], event);
    }
  }
  for (int i : textless) {
    auto found = event_of_group.find(all[i].group);
    add(i, found != event_of_group.end() ? found->second : new_event());
  }
  return events;
}

vector<string> drop_repeats(vector<PublishedEvent>& events,
                                      const vector<Edition>& previous, double threshold) {
  vector<string> dropped;
  struct Old {
    string scope, category;
    set<string> urls;
    vector<string> tokens;
  };
  vector<Old> olds;
  for (const auto& ed : previous)
    for (const auto& ev : ed.events) {
      Old o;
      o.scope = ev.scope;
      o.category = ev.category;
      for (const auto& s : ev.sources) o.urls.insert(s.url);
      o.tokens = tokenize(ev.summary + " " + ev.extended);
      olds.push_back(move(o));
    }
  if (olds.empty() || events.empty()) return dropped;

  vector<vector<string>> docs;
  for (const auto& o : olds) docs.push_back(o.tokens);
  for (const auto& ev : events) docs.push_back(tokenize(ev.summary + " " + ev.extended));
  TfIdf model;
  model.fit(docs);
  vector<SparseVec> old_vecs;
  for (size_t i = 0; i < olds.size(); ++i) old_vecs.push_back(model.transform(docs[i]));

  vector<PublishedEvent> kept;
  for (size_t k = 0; k < events.size(); ++k) {
    const auto& ev = events[k];
    SparseVec v = model.transform(docs[olds.size() + k]);
    bool repeat = false;
    for (size_t i = 0; i < olds.size() && !repeat; ++i) {
      if (olds[i].scope != ev.scope) continue;
      for (const auto& s : ev.sources)
        if (olds[i].urls.count(s.url)) repeat = true;      // same article published before
      if (cosine(v, old_vecs[i]) >= threshold) repeat = true;  // same story, other words
    }
    if (repeat) {
      dropped.push_back(ev.id);
    } else {
      kept.push_back(ev);
    }
  }
  events = move(kept);
  return dropped;
}

int run_pipeline(const Options& opt) {
  const string date = opt.date.empty() ? today_ist() : opt.date;
  if (!valid_date(date)) {
    cerr << "Invalid date: " << date << " (use YYYY-MM-DD)\n";
    return 1;
  }
  const string api_key = opt.use_ai ? env_or("NVIDIA_API_KEY", "") : "";
  const string model = env_or("NVIDIA_MODEL", cfg::AI_DEFAULT_MODEL);
  cout << "Edition " << date << (api_key.empty() ? " (no AI: extractive summaries)\n"
                                                      : " (AI summaries)\n");

  Classifier classifier;
  string model_error;
  if (!classifier.load(opt.model_path, model_error)) {
    cerr << "No classifier: " << model_error << "\n";
    return 1;
  }

  // ---- 1. feeds ----
  auto feed_defs = cfg::feeds();
  vector<FeedResult> feed_results(feed_defs.size());
  parallel_for(feed_defs.size(), 3, [&](size_t i) {
    feed_results[i] = fetch_feed(feed_defs[i], static_cast<int>(i), opt.max_per_feed);
  });
  vector<Article> articles;
  int feeds_ok = 0, feeds_503 = 0;
  for (auto& fr : feed_results) {
    if (fr.error.empty()) {
      ++feeds_ok;
      for (auto& a : fr.articles) articles.push_back(move(a));
    } else {
      cerr << "feed failed " << fr.feed.scope << "/" << fr.feed.category << ": " << fr.error << "\n";
      if (fr.status == 503) ++feeds_503;
    }
  }
  if (feeds_ok == 0) {
    if (feeds_503 == static_cast<int>(feed_results.size())) {
      cerr << "Every feed returned HTTP 503; ask the caller to retry later.\n";
      return 75;
    }
    cerr << "No feed could be read.\n";
    return 1;
  }
  cout << feeds_ok << "/" << feed_results.size() << " feeds read, " << articles.size()
            << " articles\n";

  // ---- 2. real article text (each distinct link once) ----
  map<string, size_t> first_with_link;
  vector<size_t> unique;
  for (size_t i = 0; i < articles.size(); ++i) {
    if (!articles[i].fetch) continue;  // counted as an outlet, but its text is not downloaded
    if (first_with_link.emplace(articles[i].feed_link, i).second) unique.push_back(i);
  }
  atomic<int> done{0};
  parallel_for(unique.size(), cfg::FETCH_THREADS, [&](size_t k) {
    fetch_article_text(articles[unique[k]]);
    int d = ++done;
    if (d % 25 == 0 || d == static_cast<int>(unique.size()))
      cout << "  text fetched " << d << "/" << unique.size() << "\n" << flush;
  });
  for (auto& a : articles) {
    auto found = first_with_link.find(a.feed_link);
    if (found == first_with_link.end()) continue;  // never fetched
    const Article& src = articles[found->second];
    if (&src == &a) continue;
    a.url = src.url;
    a.text = src.text;
    a.status = src.status;
    a.reason = src.reason;
    if (a.publisher.empty()) a.publisher = src.publisher;
  }
  map<string, int> status_counts;
  for (size_t i : unique) ++status_counts[status_name(articles[i].status)];
  cout << "text extraction:";
  for (const auto& [name, count] : status_counts) cout << " " << name << "=" << count;
  cout << "\n";

  // ---- 3. cluster: group articles into events ----
  vector<Event> all_events;
  for (const auto& scope : cfg::SCOPES) {
    auto events = build_events(articles, scope);
    for (auto& e : events) all_events.push_back(move(e));
  }
  const time_t now = time(nullptr);
  vector<Event*> candidates;  // events that can be published: with text and enough outlets
  for (auto& e : all_events) {
    e.category = assign_category(e, articles);
    score_event(e, articles, now);  // outlet count, rank and freshness
    bool has_text = any_of(e.articles.begin(), e.articles.end(),
                                [&](int i) { return articles[i].has_text(); });
    if (!has_text) e.drop_reason = "no_extracted_text";
    else if (e.n_publishers < cfg::MIN_PUBLISHERS) e.drop_reason = "single_publisher";
    else {
      e.id = "candidate-" + to_string(candidates.size());  // replaced once ranked
      candidates.push_back(&e);
    }
  }

  // ---- 4. summarize every candidate (the only AI step) ----
  cout << "summarizing " << candidates.size() << " events\n" << flush;
  parallel_for(candidates.size(), cfg::AI_THREADS, [&](size_t k) {
    Summary s = summarize(*candidates[k], articles, api_key, model);
    candidates[k]->summary = s.summary;
    candidates[k]->micro = s.micro;
    candidates[k]->extended = s.extended;
    candidates[k]->ai = s.ai;
  });

  // ---- 5. score ----
  for (Event* e : candidates) {
    e->keep_prob = classifier.keep_probability(event_headline(*e, articles), *e);
    if (e->demoted) e->keep_prob *= cfg::DEMOTE_FACTOR;
  }
  // The AI's score ranks the stories; the classifier above decides among equals and is the
  // fallback when a call fails (unscored stories go after scored ones).
  if (!api_key.empty() && !candidates.empty()) {
    const string score_model = env_or("NVIDIA_SCORE_MODEL", cfg::AI_SCORE_MODEL);
    // Batches of one category each.
    map<string, vector<Event*>> by_category;
    for (Event* e : candidates) by_category[e->category].push_back(e);
    vector<vector<Event*>> batches;
    for (const auto& [category, list] : by_category)
      for (size_t i = 0; i < list.size(); i += cfg::SCORE_BATCH)
        batches.emplace_back(list.begin() + i, list.begin() + min(list.size(), i + cfg::SCORE_BATCH));
    atomic<int> scored{0};
    parallel_for(batches.size(), cfg::AI_THREADS, [&](size_t b) {
      const vector<const Event*> batch(batches[b].begin(), batches[b].end());
      string error;
      const auto scores = score_ai(batch, api_key, score_model, error);
      for (size_t i = 0; i < scores.size(); ++i) {
        Event& e = *batches[b][i];
        e.ai_score = scores[i] * (e.demoted ? cfg::DEMOTE_FACTOR : 1.0);
        if (scores[i]) ++scored;
      }
      if (scores == vector<int>(batch.size(), 0))
        cerr << "scoring fallback for " << batch.front()->category << " batch: " << error << "\n";
    });
    cout << "AI scores: " << scored << "/" << candidates.size() << "\n";
  }

  // ---- 6. rank: cut off, drop what earlier editions already told the reader, keep the best ----
  vector<Event*> ranked;
  for (Event* e : candidates) {
    if (!cfg::SHOW_ALL && e->keep_prob < cfg::KEEP_CUTOFF) e->drop_reason = "classifier_discard";
    else ranked.push_back(e);
  }
  sort(ranked.begin(), ranked.end(), [](const Event* a, const Event* b) {
    if (a->scope != b->scope) return a->scope < b->scope;
    if (a->category != b->category) return a->category < b->category;
    if (a->ai_score != b->ai_score) return a->ai_score > b->ai_score;
    if (a->keep_prob != b->keep_prob) return a->keep_prob > b->keep_prob;
    return a->n_publishers > b->n_publishers;
  });

  vector<PublishedEvent> fresh;
  for (const Event* e : ranked) fresh.push_back(to_published(*e, articles));
  // Repeats go before the top N are picked, so the next best story takes a repeat's place.
  auto previous = load_recent_editions(opt.out_dir, date, cfg::PREVIOUS_EDITIONS_TO_CHECK);
  vector<string> repeats;
  if (!cfg::SHOW_ALL) repeats = drop_repeats(fresh, previous, cfg::PREVIOUS_SIMILARITY_THRESHOLD);
  const set<string> repeated(repeats.begin(), repeats.end());

  Edition edition;
  edition.date = date;
  map<pair<string, string>, int> taken;
  for (Event* e : ranked) {
    if (repeated.count(e->id)) {
      e->drop_reason = "repeat_of_previous_edition";
      continue;
    }
    int& number = taken[{e->scope, e->category}];
    if (!cfg::SHOW_ALL && number >= cfg::MAX_EVENTS_PER_CATEGORY) {
      e->drop_reason = "category_full";
      continue;
    }
    e->id = e->scope + "-" + e->category + "-" + to_string(++number);
    e->published = true;
    edition.events.push_back(to_published(*e, articles));
  }

  // ---- 7. write the site and the log ----
  write_site(opt.out_dir, edition);

  fs::create_directories(opt.log_dir);
  ofstream log(fs::path(opt.log_dir) / (date + ".jsonl"), ios::binary);
  for (const auto& e : all_events) {
    json titles = json::array(), publishers = json::array();
    set<string> pubs;
    for (int i : e.articles) {
      titles.push_back(articles[i].title);
      if (pubs.insert(articles[i].publisher).second) publishers.push_back(articles[i].publisher);
    }
    json row{{"type", "event"},
                {"date", date},
                {"scope", e.scope},
                {"category", e.category},
                {"headline", event_headline(e, articles)},
                {"n_articles", e.n_articles},
                {"n_publishers", e.n_publishers},
                {"avg_rank", e.avg_rank},
                {"age_hours", e.age_hours},
                {"coverage", e.coverage},
                {"rank_score", e.rank_score},
                {"fresh_score", e.fresh_score},
                {"score", e.score},
                {"ai_score", e.ai_score},
                {"keep_prob", e.keep_prob},
                {"demoted", e.demoted},
                {"published", e.published},
                {"drop_reason", e.drop_reason},
                {"publishers", publishers},
                {"titles", titles}};
    // Kept for every candidate so the classifier can later learn from content. Only our own
    // summaries: the fallback text is copied from publishers.
    if (e.ai) {
      row["summary"] = e.summary;
      row["extended_summary"] = e.extended;
    }
    log << row.dump() << "\n";
  }
  log << json{{"type", "run"},
              {"date", date},
              {"feeds_ok", feeds_ok},
              {"articles", articles.size()},
              {"extraction", status_counts},
              {"events_total", all_events.size()},
              {"events_published", edition.events.size()}}
             .dump()
      << "\n";

  cout << "Published " << edition.events.size() << " events to " << opt.out_dir << "/\n";
  map<string, int> per;
  for (const auto& ev : edition.events) ++per[ev.scope + "/" + ev.category];
  for (const auto& [k, v] : per) cout << "  " << k << ": " << v << "\n";

  // A broken key or retired model must not go unnoticed behind the fallback summaries.
  if (!api_key.empty() && !candidates.empty()) {
    const auto written = static_cast<size_t>(
        count_if(candidates.begin(), candidates.end(), [](const Event* e) { return e->ai; }));
    cout << "AI summaries: " << written << "/" << candidates.size() << "\n";
    if (written * 2 < candidates.size()) {
      cerr << "Most AI summaries failed (model " << model << "); see the fallback lines above.\n";
      return 3;
    }
  }
  return 0;
}

}  // namespace mt
