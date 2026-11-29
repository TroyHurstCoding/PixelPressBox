#include "yahoo.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>

bool yahooConfigured() { return CFG.yClientId.length() && CFG.yRefresh.length() && CFG.yTeamKey.length(); }

// ================================================================ parsing
// Yahoo's JSON: a team or player is an array of small objects (and arrays of objects), each holding one or two
// fields: "team": [[{"team_key":..},{"team_id":..},{"name":..},[],..], {"team_points":{..}}, ...].
// Collections are objects keyed "0", "1", ... plus "count".

static float num(JsonVariantConst v) {
  if (v.is<const char *>()) return atof(v.as<const char *>());
  return v.as<float>();
}
static String str(JsonVariantConst v) {
  if (v.is<const char *>()) return v.as<const char *>();
  if (v.is<int>()) return String(v.as<int>());
  return String();
}

// call f on every object in a Yahoo resource array (descending into nested arrays, not into objects)
static void eachPart(JsonVariantConst v, const std::function<void(JsonObjectConst)> &f) {
  if (v.is<JsonObjectConst>()) f(v.as<JsonObjectConst>());
  else if (v.is<JsonArrayConst>())
    for (JsonVariantConst x : v.as<JsonArrayConst>()) eachPart(x, f);
}

// every value stored under `key` anywhere below v (keeps digging inside matches too)
static void findAll(JsonVariantConst v, const char *key, const std::function<void(JsonVariantConst)> &f) {
  if (v.is<JsonObjectConst>()) {
    for (JsonPairConst kv : v.as<JsonObjectConst>()) {
      if (strcmp(kv.key().c_str(), key) == 0) f(kv.value());
      findAll(kv.value(), key, f);
    }
  } else if (v.is<JsonArrayConst>()) {
    for (JsonVariantConst x : v.as<JsonArrayConst>()) findAll(x, key, f);
  }
}

static YTeam teamOf(JsonVariantConst arr) {
  YTeam t;
  eachPart(arr, [&](JsonObjectConst o) {
    if (o["team_key"].is<const char *>()) t.key = o["team_key"].as<const char *>();
    if (o["name"].is<const char *>()) t.name = o["name"].as<const char *>();
    if (o["team_points"].is<JsonObjectConst>()) {
      t.pts = num(o["team_points"]["total"]);
      t.hasPts = true;
    }
    if (o["team_projected_points"].is<JsonObjectConst>()) t.proj = num(o["team_projected_points"]["total"]);
    if (!o["win_probability"].isNull()) t.winPct = (int)lroundf(num(o["win_probability"]) * 100);
    if (o["team_standings"].is<JsonObjectConst>()) {
      JsonObjectConst s = o["team_standings"];
      t.rank = (int)num(s["rank"]);
      t.wins = (int)num(s["outcome_totals"]["wins"]);
      t.losses = (int)num(s["outcome_totals"]["losses"]);
      t.ties = (int)num(s["outcome_totals"]["ties"]);
      t.pointsFor = num(s["points_for"]);
    }
  });
  return t;
}

// the two teams inside one "matchup" object
static std::vector<YTeam> teamsIn(JsonVariantConst matchup) {
  std::vector<YTeam> out;
  findAll(matchup, "team", [&](JsonVariantConst v) {
    if (!v.is<JsonArrayConst>()) return;
    YTeam t = teamOf(v);
    if (t.key.length()) out.push_back(t);
  });
  return out;
}

bool yahooParseMatchup(JsonVariantConst root, const String &myKey, YahooData &y) {
  bool found = false;
  findAll(root, "matchup", [&](JsonVariantConst m) {
    if (found || !m.is<JsonObjectConst>()) return;
    std::vector<YTeam> ts = teamsIn(m);
    const YTeam *me = nullptr, *opp = nullptr;
    for (auto &t : ts) {
      if (t.key == myKey && !me) me = &t;
      else if (t.key != myKey && !opp) opp = &t;
    }
    if (!me) return;
    found = true;
    y.week = (int)num(m["week"]);
    y.status = str(m["status"]);
    y.me = *me;
    y.haveOpp = opp != nullptr;
    y.opp = opp ? *opp : YTeam();
  });
  return found;
}

void yahooParseScoreboard(JsonVariantConst root, const String &myKey, std::vector<YMatch> &out) {
  out.clear();
  findAll(root, "matchup", [&](JsonVariantConst m) {
    if (!m.is<JsonObjectConst>()) return;
    std::vector<YTeam> ts = teamsIn(m);
    if (ts.size() < 2) return;
    YMatch x;
    x.a = ts[0];
    x.b = ts[1];
    if (x.b.key == myKey) std::swap(x.a, x.b);
    x.mine = x.a.key == myKey;
    if (x.mine) out.insert(out.begin(), x);
    else out.push_back(x);
  });
}

void yahooParseStandings(JsonVariantConst root, std::vector<YTeam> &out, String *leagueName) {
  out.clear();
  findAll(root, "team", [&](JsonVariantConst v) {
    if (!v.is<JsonArrayConst>()) return;
    YTeam t = teamOf(v);
    if (t.key.length() && t.rank > 0) out.push_back(t);
  });
  std::stable_sort(out.begin(), out.end(), [](const YTeam &a, const YTeam &b) { return a.rank < b.rank; });
  if (leagueName)
    findAll(root, "league", [&](JsonVariantConst v) {
      eachPart(v, [&](JsonObjectConst o) {
        if (o["name"].is<const char *>() && o["league_key"].is<const char *>()) *leagueName = o["name"].as<const char *>();
      });
    });
}

String yahooEspnAbbr(const String &a) {
  String s = a;
  s.toUpperCase();
  if (s == "WAS") return "WSH";
  return s;
}

String yahooLeagueOf(const String &teamKey) {
  int t = teamKey.indexOf(".t.");
  return t > 0 ? teamKey.substring(0, t) : String();
}

void yahooParseRoster(JsonVariantConst root, int side, std::vector<FptsLine> &out) {
  findAll(root, "player", [&](JsonVariantConst v) {
    if (!v.is<JsonArrayConst>()) return;
    String name, team, display, primary, slot;
    float pts = 0;
    eachPart(v, [&](JsonObjectConst o) {
      if (o["name"].is<JsonObjectConst>()) name = str(o["name"]["full"]);
      if (o["editorial_team_abbr"].is<const char *>()) team = o["editorial_team_abbr"].as<const char *>();
      if (o["display_position"].is<const char *>()) display = o["display_position"].as<const char *>();
      if (o["primary_position"].is<const char *>()) primary = o["primary_position"].as<const char *>();
      if (o["selected_position"].is<JsonArrayConst>())
        eachPart(o["selected_position"], [&](JsonObjectConst s) {
          if (s["position"].is<const char *>()) slot = s["position"].as<const char *>();
        });
      if (o["player_points"].is<JsonObjectConst>()) pts = num(o["player_points"]["total"]);
    });
    if (!name.length() || slot == "BN" || slot == "IR" || slot == "IR+" || slot == "NA") return;
    FptsLine l;
    l.side = side;
    l.name = name;
    l.team = yahooEspnAbbr(team);
    String pos = primary.length() ? primary : display;
    int comma = pos.indexOf(',');
    if (comma > 0) pos = pos.substring(0, comma);
    l.pos = pos == "DEF" ? String("DST") : pos;
    l.pts = pts;
    l.state = 'f';  // until yahooApplyGames knows better
    out.push_back(l);
  });
}

void yahooApplyGames(FptsBoard &b, const std::vector<Game> &nfl) {
  b.anyLive = b.anyStarted = false;
  for (auto &l : b.lines) {
    if (nfl.empty()) {  // no ESPN scoreboard: just show the points
      l.state = 'f';
      b.anyStarted |= l.pts != 0;
      continue;
    }
    const Game *g = nullptr;
    for (auto &x : nfl)
      if (x.away.abbr == l.team || x.home.abbr == l.team) g = &x;
    l.hasBall = false;
    if (!g) {
      l.state = 'n';  // bye
      continue;
    }
    l.state = g->state;
    b.anyLive |= g->state == 'i';
    b.anyStarted |= g->state != 'p';
    const Team &us = g->away.abbr == l.team ? g->away : g->home;
    if (g->state == 'i' && g->poss.length()) l.hasBall = l.pos == "DST" ? g->poss != us.id : g->poss == us.id;
  }
}

Card yahooMatchupCard(const YahooData &y) {
  Card c;
  c.kind = CARD_YAHOO;
  c.key = "yahoo";
  c.live = y.live();
  c.pri = c.live ? PRI_FAV_LIVE - 5 : PRI_FANTASY + 10;
  c.dwell = 8;
  c.meName = y.me.name;
  c.mePts = y.me.pts;
  c.meProj = y.me.proj;
  c.oppName = y.haveOpp ? y.opp.name : String("BYE");
  c.oppPts = y.opp.pts;
  c.oppProj = y.opp.proj;
  c.num = y.me.winPct;
  c.title = y.week ? "WK" + String(y.week) : String();
  c.text = y.status;
  return c;
}

// ================================================================ device: OAuth + downloads
#ifndef PIXELPRESSBOX_SIM
#include <Preferences.h>
#include <base64.h>
#include "net.h"

static String accessToken;
static time_t expiresAt = 0;

static String refreshToken() {
  // Yahoo may rotate refresh tokens; the newest one is kept in flash (NVS).
  Preferences prefs;
  prefs.begin("yahoo", false);
  String seed = prefs.isKey("seed") ? prefs.getString("seed", "") : String();
  String rt = prefs.isKey("rt") ? prefs.getString("rt", "") : String();
  prefs.end();
  // a new token in config.json (signed in again) wins
  if (seed != CFG.yRefresh || !rt.length()) return CFG.yRefresh;
  return rt;
}

static void saveRefresh(const String &rt) {
  Preferences prefs;
  prefs.begin("yahoo", false);
  prefs.putString("seed", CFG.yRefresh);
  prefs.putString("rt", rt);
  prefs.end();
}

static bool refresh(time_t now) {
  String auth = "Basic " + base64::encode(CFG.yClientId + ":" + CFG.ySecret);
  String body = "grant_type=refresh_token&redirect_uri=" + urlEncode(CFG.yRedirect) +
                "&refresh_token=" + urlEncode(refreshToken());
  JsonDocument d;
  int code = httpPostFormJson("https://api.login.yahoo.com/oauth2/get_token", body, auth, d);
  if (code != 200 || !d["access_token"].is<const char *>()) {
    Serial.printf("[yahoo] token refresh failed (%d)\n", code);
    return false;
  }
  accessToken = d["access_token"].as<String>();
  expiresAt = now + (d["expires_in"] | 3600) - 120;
  if (d["refresh_token"].is<const char *>()) saveRefresh(d["refresh_token"].as<String>());
  return true;
}

static bool api(const String &path, JsonDocument &d) {
  int code = httpGetJson("https://fantasysports.yahooapis.com/fantasy/v2/" + path + "?format=json", d, nullptr,
                         accessToken.c_str());
  if (code == 401) expiresAt = 0;  // token went stale early: refresh next time
  if (code != 200) Serial.printf("[yahoo] %s -> %d\n", path.c_str(), code);
  return code == 200;
}

static bool roster(const String &teamKey, int week, int side, std::vector<FptsLine> &out) {
  JsonDocument d;
  String w = String(week);
  if (!api("team/" + teamKey + "/roster;week=" + w + "/players/stats;type=week;week=" + w, d)) return false;
  yahooParseRoster(d.as<JsonVariantConst>(), side, out);
  return true;
}

bool yahooFetch(time_t now, const std::vector<Game> &nfl, unsigned what, YahooData &y) {
  if (!yahooConfigured()) return false;
  if ((!accessToken.length() || now >= expiresAt) && !refresh(now)) return false;
  {
    JsonDocument d;
    if (!api("team/" + CFG.yTeamKey + "/matchups;weeks=current", d)) return false;
    if (!yahooParseMatchup(d.as<JsonVariantConst>(), CFG.yTeamKey, y)) return false;
  }
  y.ok = true;
  y.leagueKey = yahooLeagueOf(CFG.yTeamKey);
  String wk = y.week ? ";week=" + String(y.week) : String();
  if ((what & YAHOO_SCORES) && y.leagueKey.length()) {
    JsonDocument d;
    if (api("league/" + y.leagueKey + "/scoreboard" + wk, d)) {
      std::vector<YMatch> sb;
      yahooParseScoreboard(d.as<JsonVariantConst>(), CFG.yTeamKey, sb);
      if (!sb.empty()) y.scoreboard = sb;
    }
  }
  if ((what & YAHOO_STANDINGS) && y.leagueKey.length()) {
    JsonDocument d;
    if (api("league/" + y.leagueKey + "/standings", d)) {
      std::vector<YTeam> st;
      yahooParseStandings(d.as<JsonVariantConst>(), st, &y.leagueName);
      if (!st.empty()) y.standings = st;
    }
  }
  if ((what & YAHOO_ROSTERS) && y.week) {
    FptsBoard b;
    bool ok = roster(CFG.yTeamKey, y.week, 0, b.lines);
    if (ok && y.haveOpp) ok = roster(y.opp.key, y.week, 1, b.lines);
    if (ok) {
      b.ok = !b.lines.empty();
      b.meLabel = y.me.name;
      b.oppLabel = y.haveOpp ? y.opp.name : String("BYE");
      b.me = y.me.pts;  // Yahoo's own totals (include anything the lineup lines don't, e.g. stat corrections)
      b.opp = y.opp.pts;
      b.week = y.week;
      yahooApplyGames(b, nfl);
      y.board = b;
    }
  } else if (y.board.ok) {  // keep the totals current between roster downloads
    y.board.me = y.me.pts;
    y.board.opp = y.opp.pts;
  }
  return true;
}
#endif
