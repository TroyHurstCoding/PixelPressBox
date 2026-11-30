#include "playlist.h"
#include <algorithm>

bool isFavoriteGame(const Game &g) {
  return CFG.isFavorite(g.league, g.away.abbr) || CFG.isFavorite(g.league, g.home.abbr);
}

int priorityOf(const Game &g, time_t now) {
  const bool fav = isFavoriteGame(g);
  const bool all = Settings::has(CFG.showAll, g.league);
  const long finalSecs = CFG.finalsHours * 3600L;
  const long preSecs = CFG.upcomingHours * 3600L;
  const long endedAgo = (long)(now - (g.start + 4 * 3600));  // finals have no end time; ~4h after start
  if (fav) {
    if (g.state == 'i') return PRI_FAV_LIVE;
    if (g.state == 'p' && g.start - now <= preSecs) return PRI_FAV_PRE;
    if (g.state == 'f' && endedAgo <= finalSecs) return PRI_FAV_FINAL;
    return 0;
  }
  if (all) {
    if (g.state == 'i') return PRI_ALL_LIVE;
    if (g.state == 'f' && endedAgo <= finalSecs) return PRI_ALL_FINAL;
    if (g.state == 'p' && g.start - now <= preSecs) return PRI_ALL_PRE;
  }
  return 0;
}

std::vector<Card> buildCards(const std::vector<Game> &games, time_t now, const std::vector<Card> &extra) {
  std::vector<Card> cards;
  for (auto &g : games) {
    int p = priorityOf(g, now);
    if (p <= 0) continue;
    Card c;
    c.kind = CARD_GAME;
    c.key = g.key();
    c.pri = p;
    c.dwell = (p == PRI_FAV_LIVE) ? CFG.dwellFavLive : CFG.dwellDefault;
    c.game = g;
    cards.push_back(c);
  }
  for (auto &e : extra) cards.push_back(e);
  std::stable_sort(cards.begin(), cards.end(), [](const Card &a, const Card &b) {
    if (a.pri != b.pri) return a.pri > b.pri;
    time_t sa = a.kind == CARD_GAME ? a.game.start : 0, sb = b.kind == CARD_GAME ? b.game.start : 0;
    return sa < sb;
  });
  return cards;
}

std::vector<Card> makePlaylist(const std::vector<Card> &cards) {
  std::vector<Card> take, rest;
  for (auto &c : cards) (c.pri >= PRI_FAV_LIVE ? take : rest).push_back(c);
  if (take.empty()) return rest;
  int every = std::max(1, CFG.takeoverMixEvery);
  if (every == 1 || rest.empty()) return take;
  std::vector<Card> out;
  size_t ti = 0;
  for (auto &o : rest) {  // (every-1) favorite cards, then 1 other card
    for (int k = 0; k < every - 1; k++) out.push_back(take[ti++ % take.size()]);
    out.push_back(o);
  }
  return out;
}

void Rotator::update(const std::vector<Card> &pl) {
  String cur = (!items.empty() && i < items.size()) ? items[i].key : String();
  items = pl;
  i = 0;
  if (cur.length())
    for (size_t k = 0; k < items.size(); k++)
      if (items[k].key == cur) { i = k; break; }
}

const Card *Rotator::current() {
  if (items.empty()) return nullptr;
  i %= items.size();
  return &items[i];
}

void Rotator::advance() {
  if (!items.empty()) i = (i + 1) % items.size();
}

bool Rotator::select(const String &key) {
  for (size_t k = 0; k < items.size(); k++)
    if (pinKeyOf(items[k]) == key) {
      i = k;
      return true;
    }
  return false;
}

String pinKeyOf(const Card &c) {
  if (c.kind == CARD_CLOCK) return "clock";
  int hash = c.key.indexOf('#');  // "fire#2": the second showing of a weighted screen
  return hash > 0 ? c.key.substring(0, hash) : c.key;
}

// ---------------------------------------------------------------- curation
// Built-in rules. Anything not listed: weight 1, any time. Hours are local; to < from wraps past midnight.
struct DefaultRule {
  const char *key;
  int weight, from, to;
  uint16_t months;  // 0 = all year
  bool atWork;      // false: kept off weekdays 9-5
  int boostMonth;   // this month (1-12) the weight goes up by one; 0 = none
};
static const uint16_t WINTER = (1 << 10) | (1 << 11) | (1 << 0) | (1 << 1);  // Nov-Feb
static const DefaultRule DEFAULTS[] = {
    {"fire", 1, 16, 24, WINTER, true, 12},  // a fireplace on winter evenings, more often in December
    {"aquarium", 1, -1, -1, 0, true, 0},  {"pendulum", 1, -1, -1, 0, true, 0},
    {"cradle", 1, -1, -1, 0, true, 0},
    // games and toys: not in the middle of the workday
    {"snake", 1, -1, -1, 0, false, 0},    {"breakout", 1, -1, -1, 0, false, 0},
    {"bounce", 1, -1, -1, 0, false, 0},   {"eyes", 1, -1, -1, 0, false, 0},
    {"fortune", 1, -1, -1, 0, false, 0},  {"party", 1, -1, -1, 0, false, 0},
    {"maze", 1, -1, -1, 0, false, 0},     {"slots", 1, -1, -1, 0, false, 0},
};

Settings::RotRule rotationRule(const String &key) {
  Settings::RotRule r;
  r.weight = 1, r.atWork = 1;
  for (auto &d : DEFAULTS)
    if (key == d.key) {
      r.weight = d.weight, r.from = d.from, r.to = d.to, r.months = d.months, r.atWork = d.atWork;
      break;
    }
  auto it = CFG.rotation.find(key);
  if (it != CFG.rotation.end()) {  // the owner's choice wins, field by field
    const Settings::RotRule &o = it->second;
    if (o.weight >= 0) r.weight = o.weight;
    if (o.from >= 0 || o.to >= 0) r.from = o.from, r.to = o.to;
    if (o.months) r.months = o.months;
    if (o.atWork >= 0) r.atWork = o.atWork;
  }
  return r;
}

int rotationWeight(const String &key, time_t now) {
  Settings::RotRule r = rotationRule(key);
  if (r.weight <= 0) return 0;
  struct tm lt;
  localtime_r(&now, &lt);
  int h = lt.tm_hour;
  if (r.from >= 0 && r.to >= 0 && r.from != r.to) {
    int to = r.to % 24;
    bool in = r.from < to ? (h >= r.from && h < to) : (h >= r.from || h < to);
    if (r.to == 24) in = h >= r.from;
    if (!in) return 0;
  }
  if (r.months && !(r.months & (1 << lt.tm_mon))) return 0;
  if (!r.atWork && lt.tm_wday >= 1 && lt.tm_wday <= 5 && h >= 9 && h < 17) return 0;
  int w = r.weight;
  if (CFG.rotation.find(key) == CFG.rotation.end() || CFG.rotation.at(key).weight < 0)
    for (auto &d : DEFAULTS)
      if (key == d.key && d.boostMonth == lt.tm_mon + 1) w++;
  return std::min(3, w);
}

bool isFillerCard(const Card &c) { return c.pri < PRI_ALL_PRE && c.kind != CARD_CLOCK && c.kind != CARD_GAME; }

std::vector<Card> curateCards(const std::vector<Card> &cards, time_t now, bool favLive, bool meetingSoon) {
  std::vector<Card> out;
  std::vector<std::pair<size_t, Card>> extra;  // second / third showings, placed half a round later
  for (auto &c : cards) {
    if (!isFillerCard(c)) {
      out.push_back(c);
      continue;
    }
    if (favLive || meetingSoon) continue;  // filler steps aside while something matters
    int w = rotationWeight(c.key, now);
    if (w <= 0) continue;
    out.push_back(c);
    for (int k = 2; k <= w; k++) {
      Card d = c;
      d.key = c.key + "#" + String(k);
      extra.push_back({out.size() - 1, d});
    }
  }
  if (extra.empty()) return out;
  size_t n = out.size();
  std::vector<Card> res = out;  // insert each copy about half the list after its first showing
  for (size_t e = extra.size(); e-- > 0;) {
    size_t at = std::min(res.size(), extra[e].first + 1 + n / 2);
    res.insert(res.begin() + at, extra[e].second);
  }
  return res;
}

String cardLabel(const Card &c) {
  switch (c.kind) {
    case CARD_CLOCK: return "Clock";
    case CARD_GAME: {
      String l = c.game.away.abbr + " @ " + c.game.home.abbr;
      l.toUpperCase();
      return l + " (" + c.game.league + ")";
    }
    case CARD_FANTASY: return "Fantasy: " + c.title;
    case CARD_YAHOO: return "Yahoo fantasy matchup";
    case CARD_MEETING: return c.key == "mtg:now" ? "Current meeting" : "Next meeting";
    case CARD_TODO: return "To-do list";
    case CARD_COUNTDOWN: return "Countdown: " + c.title;
    case CARD_MUSIC: return "Now playing";
    case CARD_HOLIDAY: return "Holiday: " + c.text;
    case CARD_SUNMOON: return "Sun & moon";
    case CARD_PROGRESS: return "Date progress";
    case CARD_WEATHER: return "Weather details";
    case CARD_UFC: return "Next UFC event";
    case CARD_STANDINGS: return c.title + " standings";
    case CARD_HISTORY: return "Today in history";
    case CARD_WORD: return "Word of the day";
    case CARD_JOKE: return "Dad joke";
    case CARD_TETRIS: return "Tetris clock";
    case CARD_RAIN: return "Digital rain";
    case CARD_FIRE: return "Fireplace";
    case CARD_BOUNCE: return "Bouncing logo";
    case CARD_SNAKE: return "Snake";
    case CARD_BREAKOUT: return "Breakout";
    case CARD_IMAGES: return "Image shuffle";
    case CARD_NIXIE: return "Nixie clock";
    case CARD_BIGCLOCK: return "Big clock";
    case CARD_WORDCLOCK: return "Word clock";
    case CARD_AQUARIUM: return "Aquarium";
    case CARD_PENDULUM: return "Double pendulum";
    case CARD_CRADLE: return "Newton's cradle";
    case CARD_WATER: return "Water (tilt it)";
    case CARD_BEER: return "Beer glass (portrait)";
    case CARD_PCLOCK: return "Tall clock (portrait)";
    case CARD_HOURGLASS: return "Hourglass (portrait)";
    case CARD_LAVA: return "Lava lamp (portrait)";
    case CARD_TRIVIA: return "Trivia";
    case CARD_FACT: return "Fun fact / quote";
    case CARD_BILLBOARD: return "Billboard throwback";
    case CARD_FLYW: return "Fly the W";
    case CARD_ISS: return "Space station map";
    case CARD_PLANETS: return "Planets tonight";
    case CARD_NATDAY: return "National day";
    case CARD_SURF: return "Surf report";
    case CARD_HN: return "Hacker News";
    case CARD_BINARY: return "Binary clock";
    case CARD_SUNARC: return "Sun-arc clock";
    case CARD_CITY: return "City clock";
    case CARD_WORLD: return "World clock";
    case CARD_SAND: return "Sand clock";
    case CARD_WINPROB: return "Win probability: " + c.title;
    case CARD_GOLF: return "Golf leaderboard";
    case CARD_NEXTGAME: return "Next game: " + c.title;
    case CARD_HIGHLIGHT: return "Top performer: " + c.title;
    case CARD_FPTS: return "Fantasy points";
    case CARD_YSCORES: return "Fantasy league scoreboard";
    case CARD_YSTAND: return "Fantasy league standings";
    case CARD_VISUALIZER: return "Sound visualizer";
    case CARD_LIFE: return "Game of Life";
    case CARD_FLIGHTS: return "Planes overhead";
    case CARD_FLAP: return "Split-flap clock";
    case CARD_DIALS: return "Analog clock with dials";
    case CARD_TERMINAL: return "Terminal clock";
    case CARD_SLOTS: return "Slot-machine clock";
    case CARD_WEEKS: return "Life in weeks";
    case CARD_EYES: return "Robot eyes";
    case CARD_EIGHTBALL: return "Fortune ball";
    case CARD_PARTY: return "Party tools";
    case CARD_MAZE: return "Maze";
    case CARD_PET: return "Pixel pet";
    case CARD_SANDTIMER: return "Sand timer";
    case CARD_LAUNCH: return "Next launch: " + c.title;
    case CARD_PLAYOFF: return "Playoff race: " + c.title;
    case CARD_WAITS: return "Ride waits";
    case CARD_STOCK: return "Stock: " + c.title;
    case CARD_NEWS: return "News alerts";
    case CARD_LASTPLAY: return "Last play: " + c.title;
    case CARD_DRIVE: return "Drive time";
    case CARD_LOTTO: return "Powerball";
    case CARD_PICKEM: return "Pick'em";
    case CARD_NOISE: return "Noise meter";
  }
  return c.key;
}
