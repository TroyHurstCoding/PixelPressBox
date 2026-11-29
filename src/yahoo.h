// yahoo.h - Yahoo Fantasy football through the official API (OAuth 2.0 refresh token from tools/yahoo_auth.py).
// When the "yahoo" block is filled in, Yahoo is the source for every fantasy score on the clock:
//   - CARD_YAHOO    this week's matchup: both totals, projections, Yahoo's win probability
//   - CARD_FPTS     both starting lineups with each player's Yahoo points (live state from the ESPN scoreboard)
//   - CARD_YSCORES  every matchup in the league this week
//   - CARD_YSTAND   the league standings
// and the ESPN-computed fantasy points (fantasy.cpp) are not downloaded.
#pragma once
#include <ArduinoJson.h>
#include <vector>
#include "playlist.h"

struct YahooData {
  bool ok = false;             // the matchup call worked at least once
  int week = 0;
  String status;               // matchup status: "preevent" | "midevent" | "postevent"
  String leagueKey, leagueName;
  YTeam me, opp;
  bool haveOpp = false;
  std::vector<YMatch> scoreboard;  // every matchup this week, mine first
  std::vector<YTeam> standings;    // by rank
  FptsBoard board;                 // starters only, Yahoo points
  bool live() const { return status == "midevent" || board.anyLive; }
};

bool yahooConfigured();

// device: refresh. what = YAHOO_* bits. nfl = this week's ESPN NFL scoreboard (who is playing / has the ball).
// Parts that fail keep their old values. Returns false if the matchup itself could not be read.
enum { YAHOO_SCORES = 1, YAHOO_STANDINGS = 2, YAHOO_ROSTERS = 4 };
bool yahooFetch(time_t now, const std::vector<Game> &nfl, unsigned what, YahooData &y);

// ---- pure parsers (desktop tested against Yahoo's JSON)
bool yahooParseMatchup(JsonVariantConst root, const String &myKey, YahooData &y);
void yahooParseScoreboard(JsonVariantConst root, const String &myKey, std::vector<YMatch> &out);
void yahooParseStandings(JsonVariantConst root, std::vector<YTeam> &out, String *leagueName = nullptr);
void yahooParseRoster(JsonVariantConst root, int side, std::vector<FptsLine> &out);  // starters only
void yahooApplyGames(FptsBoard &b, const std::vector<Game> &nfl);                   // state / hasBall from ESPN
String yahooEspnAbbr(const String &yahooAbbr);                                     // "Was" -> "WSH", "Buf" -> "BUF"
String yahooLeagueOf(const String &teamKey);                                       // "461.l.9.t.3" -> "461.l.9"
Card yahooMatchupCard(const YahooData &y);                                         // CARD_YAHOO
