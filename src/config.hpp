// Every number you might want to tune lives in this one file.
#pragma once
#include <map>
#include <string>
#include <vector>

using namespace std;

namespace mt::cfg {

// ---- what to publish ----
// true = publish every summarized event: no cut-off, no limit per category, repeats of earlier
// editions included. Set to false to rank and filter with the three settings below.
inline constexpr bool SHOW_ALL = true;
inline constexpr int MAX_EVENTS_PER_CATEGORY = 4;
inline constexpr int MIN_PUBLISHERS = 2;           // an event needs this many different outlets
inline constexpr double KEEP_CUTOFF = 0.2;         // minimum classifier keep probability (0..1)

// ---- AI scoring: how each summarized event is ranked ----
inline constexpr int SCORE_BATCH = 25;  // summaries sent in one scoring call
// Every scoring prompt is SCORE_RULES followed by the part for the batch's category.
inline const char* SCORE_RULES = R"(You are a strict news editor. Score how much each story is worth a reader's time, from 1 to 10.
9-10: major consequences for many people. 7-8: clearly important. 4-6: real news of limited consequence.
1-3: should not be in a news digest.

Always 1-3: opinion and commentary; explainers and "why" pieces with nothing new; gossip; promotion and
advertising; unsupported allegations; lifestyle and motivational content; trivial local events;
clickbait; predictions and speculation; talks, conferences, inaugurations and speeches.

Stories are sometimes filed under the wrong category. Score what happened: deadly accidents,
disasters, attacks and wars are 7 or more in any category.

Judge the content, not only the headline. A small area does not make a story unimportant. The event
should have happened. Do not infer missing facts. Avoid political bias.)";

inline const std::map<std::string, std::string> CATEGORY_RULES = {
    {"politics",
     "These are POLITICS and world affairs stories.\n"
     "High: wars, major escalations, military strikes and missile launches; ceasefires and peace deals; "
     "laws, policies, tariffs and sanctions with real impact; elections and changes of government; "
     "important court judgments; verified allegations against officials.\n"
     "Low: what a politician said, claimed or threatened with no action taken; party squabbles; "
     "ceremonial visits."},
    {"tragedies",
     "These are CRIME, ACCIDENT and DISASTER stories.\n"
     "High: wars, major escalations and missile launches that cause harm; attacks; disasters and "
     "accidents with many dead or injured; serious crime, fraud and corruption; public safety "
     "dangers; new arrests, charges, verdicts or inquiry findings.\n"
     "Low: minor incidents with no one seriously hurt; crime stories with nothing new."},
    {"business",
     "These are BUSINESS and economy stories.\n"
     "High: economic policy, central bank and tariff decisions; large layoffs, closures, bankruptcies "
     "and mergers; corporate fraud and fines; market moves with a clear cause and wide effect.\n"
     "Low: daily share price moves; stock tips; product launches; routine results; company publicity."},
    {"science",
     "These are SCIENCE, technology and environment stories.\n"
     "High: meaningful discoveries and research results; significant technology developments; "
     "environmental damage and violations; space missions; major infrastructure.\n"
     "Low: gadget launches and leaks; how-to and health tips; company publicity."},
    {"sports",
     "These are SPORTS stories. For sport, what follows overrides the shared rules above.\n"
     "High: match results and scores; standings and qualification; completed transfers and credible "
     "transfer rumours; injuries; team selection; also titles, records, bans, doping, legal cases "
     "and deaths. Bigger teams, players and competitions score higher.\n"
     "Low: opinion, previews and score predictions, betting and fantasy tips, trade ideas, "
     "tributes, honours, jersey retirements, lifestyle and publicity."},
    {"entertainment",
     "These are ENTERTAINMENT stories. Be very strict: most score 1-3.\n"
     "High: deaths of major figures; criminal or court cases; industry-wide decisions, strikes or "
     "major company deals.\n"
     "Low: gossip, relationships, box office counts, trailers, reviews, reality shows, publicity."},
};

// Scoring uses a larger model than summaries (override with NVIDIA_SCORE_MODEL).
inline const char* AI_SCORE_MODEL = "nvidia/nemotron-3-ultra-550b-a55b";

// ---- grouping articles into events ----
// Two articles are "the same event" when their texts are at least this similar (0..1).
// Lower = more merging, higher = more separate events.
inline constexpr double CLUSTER_THRESHOLD = 0.30;

// ---- importance score = weighted mix of three things, each 0..1 ----
// No longer decides what is published (the classifier does); still logged and saved for comparison.
inline constexpr double W_COVERAGE = 0.6;        // how many different outlets covered it
inline constexpr double W_RANK = 0.2;            // how high Google ranked it
inline constexpr double W_FRESH = 0.2;           // how recent it is
inline constexpr int COVERAGE_SATURATION = 8;    // outlets at which coverage reaches 1.0
inline constexpr int FEED_ITEMS = 20;            // items read from each India keyword feed
inline constexpr double FRESH_DECAY_HOURS = 24;  // freshness halves roughly every ~17 hours

// ---- keeping local / off-topic stories out ----
// Headlines containing any of these phrases get score and keep probability multiplied by DEMOTE_FACTOR.
inline const vector<string> DEMOTE_PHRASES = {"high school", "ihsaa", "ihsa", "athletics"};
inline constexpr double DEMOTE_FACTOR = 0.5;

// An event's category = its feed votes + KEYWORD_WEIGHT for each distinct category word found in
// its headlines. This fixes stories a keyword feed put in the wrong section (e.g. a "stock market
// crash" found by the tragedies feed). Words are matched after light stemming (trailing "s" dropped).
inline constexpr double KEYWORD_WEIGHT = 2.0;
inline const map<string, vector<string>> CATEGORY_KEYWORDS = {
    {"politics", {"government", "parliament", "election", "minister", "court", "president", "senate",
                  "congress", "vote", "voter", "poll", "bill", "law", "policy", "party", "prime",
                  "supreme", "verdict", "ruling", "treaty", "sanction", "diplomat", "cabinet",
                  "lawmaker", "governor", "mayor", "campaign", "bjp", "trump", "modi", "tribunal",
                  "judge", "talks", "summit", "war", "ceasefire", "military", "troops", "peace",
                  "protest", "protesters", "arrest", "arrested", "pope", "royal", "king", "queen"}},
    {"sports", {"match", "cricket", "football", "tennis", "league", "cup", "tournament", "wicket",
                "score", "goal", "win", "beat", "champion", "olympics", "medal", "playoff", "final",
                "coach", "team", "player", "ipl", "nba", "nfl", "fifa", "innings", "series", "game",
                "season", "defeat", "squad", "odi", "t20", "retires", "hockey", "badminton", "grand",
                "prix", "formula", "rugby", "mlb", "premier", "uefa", "olympic", "athlete"}},
    {"business", {"stock", "market", "economy", "inflation", "company", "bank", "trade", "jobs",
                  "earnings", "revenue", "profit", "share", "sensex", "nifty", "investor", "budget",
                  "tax", "gdp", "rate", "merger", "ipo", "tariff", "price", "oil", "rupee", "dollar",
                  "startup", "fund", "loan", "wall", "street"}},
    {"science", {"science", "scientist", "research", "study", "technology", "tech", "space", "nasa",
                 "isro", "artificial", "intelligence", "cyber", "hack", "breach", "satellite",
                 "launch", "robot", "quantum", "chip", "semiconductor", "software", "climate",
                 "discovery", "vaccine", "rocket", "mission", "semicon", "astronaut", "telescope",
                 "asteroid", "openai", "chatgpt", "iphone", "google", "apple", "microsoft"}},
    {"entertainment", {"film", "movie", "actor", "actress", "music", "song", "album", "show",
                       "bollywood", "hollywood", "award", "emmy", "oscar", "festival", "director",
                       "trailer", "singer", "concert", "celebrity", "netflix", "release",
                       "premiere", "cast"}},
    {"tragedies", {"killed", "dead", "death", "died", "injured", "dies", "fire", "crash", "earthquake",
                   "flood", "explosion", "collapse", "accident", "tragedy", "victim", "disaster",
                   "blast", "storm", "hurricane", "cyclone", "wildfire", "shooting", "attack",
                   "missing", "rescue", "toll", "casualty", "drowned", "landslide", "hurt", "arson",
                   "bomb", "terror", "massacre", "plane", "derail", "wreck", "shot", "stabbed",
                   "stabbing", "knife", "hostage", "gunman", "gun", "murder", "kidnap"}},
};

// ---- repeats from earlier editions ----
inline constexpr double PREVIOUS_SIMILARITY_THRESHOLD = 0.5;
inline constexpr int PREVIOUS_EDITIONS_TO_CHECK = 2;

// ---- article text extraction ----
inline constexpr int MIN_SHORT_WORDS = 40;
inline constexpr int MIN_FULL_WORDS = 120;
inline constexpr int MAX_TEXT_CHARS = 6000;

// ---- summary limits ----
inline constexpr int SUMMARY_MAX_WORDS = 40;
inline constexpr int MICRO_MAX_WORDS = 20;
inline constexpr int EXTENDED_MAX_WORDS = 150;

// ---- networking ----
inline constexpr int HTTP_TIMEOUT_SECONDS = 15;
inline constexpr int FETCH_THREADS = 6;
inline constexpr int AI_THREADS = 8;  // summaries are slow (reasoning model), so run many at once

inline const char* AI_ENDPOINT = "https://integrate.api.nvidia.com/v1/chat/completions";
inline const char* AI_DEFAULT_MODEL = "nvidia/nemotron-3.5-lightning-30b-a3b";

inline const vector<string> SCOPES = {"national", "international"};
inline const vector<string> CATEGORIES = {
    "politics", "sports", "business", "science", "entertainment", "tragedies"};

struct Feed {
  string scope;
  string category;  // "world" = not split by Google; our rules sort it into categories
  string url;
  int max_items;
};

// India: 6 keyword searches, one per category.
// International: Google's World topic feed (non-US edition). Google does not split it into
// categories, so pipeline/score.cpp sorts each event into one using the keyword lists above.
inline constexpr int WORLD_FEED_ITEMS = 60;
inline const char* WORLD_FEED_URL =
    "https://news.google.com/rss/topics/CAAqJggKIiBDQkFTRWdvSUwyMHZNRGx1YlY4U0FtVnVHZ0pWVXlnQVAB"
    "?hl=en-GB&gl=GB&ceid=GB:en";

// International sports: Google's Sports topic feed from several countries' editions, so the
// section is not tied to one country's sport. Only English editions work with this pipeline.
// Germany, China and Hong Kong have no English edition on Google News (the request is redirected).
inline constexpr int SPORTS_FEED_ITEMS = 20;
inline const char* SPORTS_TOPIC_ID = "CAAqJggKIiBDQkFTRWdvSUwyMHZNRFp1ZEdvU0FtVnVHZ0pWVXlnQVAB";
struct Edition {
  const char* hl;
  const char* gl;
  const char* ceid;
};
inline const vector<Edition> SPORTS_EDITIONS = {
    {"en-US", "US", "US:en"},  // United States
    {"en-GB", "GB", "GB:en"},  // United Kingdom
    {"en-AU", "AU", "AU:en"},  // Australia
    {"en-ZA", "ZA", "ZA:en"},  // South Africa
};

inline vector<Feed> feeds() {
  const string in = "&hl=en-IN&gl=IN&ceid=IN:en";
  const string base = "https://news.google.com/rss/search?q=";
  const int n = FEED_ITEMS;
  vector<Feed> list;
  for (const auto& ed : SPORTS_EDITIONS) {
    list.push_back({"international", "sports",
                    string("https://news.google.com/rss/topics/") + SPORTS_TOPIC_ID +
                        "?hl=" + ed.hl + "&gl=" + ed.gl + "&ceid=" + ed.ceid,
                    SPORTS_FEED_ITEMS});
  }
  const vector<Feed> core = {
      {"national", "politics", base + "India+(government+OR+parliament+OR+election+OR+minister+OR+court)+when:1d" + in, n},
      {"national", "sports", base + "India+(sports+OR+cricket+OR+football)+when:1d" + in, n},
      {"national", "business", base + "India+(business+OR+economy+OR+market+OR+company+OR+inflation+OR+budget)+when:1d" + in, n},
      {"national", "science", base + "India+(science+OR+technology+OR+AI+OR+space+OR+cybersecurity)+when:1d" + in, n},
      {"national", "entertainment", base + "India+(actor+OR+film+OR+music+OR+entertainment)+when:1d" + in, n},
      {"national", "tragedies", base + "India+(earthquake+OR+accident+OR+fire+OR+explosion+OR+flood+OR+crash)+when:1d" + in, n},
      {"international", "world", WORLD_FEED_URL, WORLD_FEED_ITEMS},
  };
  list.insert(list.end(), core.begin(), core.end());
  return list;
}

}  // namespace mt::cfg
