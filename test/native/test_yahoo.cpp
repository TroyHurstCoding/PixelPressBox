// Desktop test for the Yahoo Fantasy parsers: matchup, league scoreboard, standings and a roster with points,
// in Yahoo's JSON shape (fixtures/yahoo_*_sample.json), plus the ESPN live-state overlay for the lineup board.
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#include "Arduino.h"
#include <ArduinoJson.h>
#include <cmath>
#include <fstream>
#include <sstream>
#include "../../src/net.h"
#include "../../src/yahoo.h"

Settings CFG;

static JsonDocument load(const char *p) {
  std::ifstream f(p);
  std::stringstream s;
  s << f.rdbuf();
  JsonDocument d;
  if (deserializeJson(d, s.str(), DeserializationOption::NestingLimit(JSON_NESTING))) printf("bad json %s\n", p);
  return d;
}
static bool near(float a, float b) { return fabsf(a - b) < 0.011f; }
static int fails = 0;
#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fails++;                                            \
    }                                                     \
  } while (0)

int main() {
  const String me = "461.l.12345.t.3";
  CHECK(yahooLeagueOf(me) == "461.l.12345");
  CHECK(yahooEspnAbbr("Was") == "WSH");
  CHECK(yahooEspnAbbr("Buf") == "BUF");

  // ---- matchup
  YahooData y;
  JsonDocument m = load("fixtures/yahoo_matchup_sample.json");
  CHECK(yahooParseMatchup(m.as<JsonVariantConst>(), me, y));
  CHECK(y.week == 12);
  CHECK(y.status == "midevent");
  CHECK(y.me.name == "Gridiron Gang");
  CHECK(near(y.me.pts, 87.46f) && near(y.me.proj, 112.30f));
  CHECK(y.me.winPct == 62);
  CHECK(y.haveOpp && y.opp.key == "461.l.12345.t.7");
  CHECK(near(y.opp.pts, 80.10f) && y.opp.winPct == 38);
  CHECK(!yahooParseMatchup(m.as<JsonVariantConst>(), "461.l.12345.t.99", y));  // not my league
  Card c = yahooMatchupCard(y);
  CHECK(c.kind == CARD_YAHOO && c.num == 62 && c.title == "WK12" && c.live);

  // ---- league scoreboard: mine first, my team on the "a" side
  std::vector<YMatch> sb;
  JsonDocument s = load("fixtures/yahoo_scoreboard_sample.json");
  yahooParseScoreboard(s.as<JsonVariantConst>(), me, sb);
  CHECK(sb.size() == 2);
  CHECK(sb.size() == 2 && sb[0].mine && sb[0].a.key == me && near(sb[0].b.pts, 80.10f));
  CHECK(sb.size() == 2 && !sb[1].mine && sb[1].a.name == "Alpha Dogs" && near(sb[1].b.pts, 88.5f));

  // ---- standings: sorted by rank, record and league name
  std::vector<YTeam> st;
  String league;
  JsonDocument sd = load("fixtures/yahoo_standings_sample.json");
  yahooParseStandings(sd.as<JsonVariantConst>(), st, &league);
  CHECK(league == "Office League");
  CHECK(st.size() == 4);
  if (st.size() == 4) {
    CHECK(st[0].key == me && st[0].wins == 9 && st[0].losses == 2 && near(st[0].pointsFor, 1250));
    CHECK(st[1].name == "Beta Blitz" && st[1].rank == 2);
    CHECK(st[3].rank == 4 && st[3].ties == 1);
  }

  // ---- roster: starters only, DEF -> DST, first listed position, Yahoo abbreviations -> ESPN
  FptsBoard b;
  JsonDocument r = load("fixtures/yahoo_roster_sample.json");
  yahooParseRoster(r.as<JsonVariantConst>(), 0, b.lines);
  CHECK(b.lines.size() == 4);  // bench and IR left out
  if (b.lines.size() == 4) {
    CHECK(b.lines[0].name == "Josh Allen" && b.lines[0].pos == "QB" && b.lines[0].team == "BUF" && near(b.lines[0].pts, 23.46f));
    CHECK(b.lines[1].pos == "WR" && b.lines[1].team == "WSH" && near(b.lines[1].pts, 11.2f));
    CHECK(b.lines[2].pos == "DST" && b.lines[2].team == "BUF" && near(b.lines[2].pts, 6));
    CHECK(b.lines[3].pos == "WR" && b.lines[3].team == "DET");
  }

  // ---- live state from the ESPN scoreboard
  std::vector<Game> nfl(2);
  nfl[0].state = 'i';
  nfl[0].away.abbr = "MIA", nfl[0].away.id = "15";
  nfl[0].home.abbr = "BUF", nfl[0].home.id = "2";
  nfl[0].poss = "2";
  nfl[1].state = 'f';
  nfl[1].away.abbr = "WSH", nfl[1].home.abbr = "DAL";
  yahooApplyGames(b, nfl);
  CHECK(b.anyLive && b.anyStarted);
  if (b.lines.size() == 4) {
    CHECK(b.lines[0].state == 'i' && b.lines[0].hasBall);   // Buffalo has the ball: Allen on the field
    CHECK(b.lines[2].state == 'i' && !b.lines[2].hasBall);  // ...so the Bills D/ST is not
    CHECK(b.lines[1].state == 'f');
    CHECK(b.lines[3].state == 'n');                          // Detroit not on the scoreboard: bye
  }
  yahooApplyGames(b, {});
  CHECK(b.lines.size() == 4 && b.lines[3].state == 'f' && b.anyStarted && !b.anyLive);

  printf(fails ? "yahoo: %d FAILED\n" : "yahoo: all passed\n", fails);
  return fails ? 1 : 0;
}
