// playlist.h - what to show, in what order, for how long (same rules as the CircuitPython version).
#pragma once
#include "model.h"

enum CardKind { CARD_GAME, CARD_FANTASY, CARD_YAHOO, CARD_CLOCK, CARD_MEETING, CARD_TODO, CARD_COUNTDOWN, CARD_MUSIC,
                CARD_HOLIDAY, CARD_SUNMOON, CARD_PROGRESS, CARD_WEATHER, CARD_UFC,
                CARD_STANDINGS, CARD_HISTORY, CARD_WORD, CARD_JOKE, CARD_TETRIS, CARD_RAIN,
                CARD_FIRE, CARD_BOUNCE, CARD_SNAKE, CARD_BREAKOUT, CARD_IMAGES, CARD_NIXIE, CARD_BIGCLOCK,
                CARD_WORDCLOCK,
                // batch 3
                CARD_AQUARIUM, CARD_PENDULUM, CARD_CRADLE, CARD_WATER,
                CARD_BEER, CARD_PCLOCK, CARD_HOURGLASS, CARD_LAVA,        // portrait
                CARD_TRIVIA, CARD_FACT, CARD_BILLBOARD, CARD_FLYW, CARD_ISS, CARD_PLANETS, CARD_NATDAY,
                CARD_SURF, CARD_HN,
                // batch 4
                CARD_BINARY, CARD_SUNARC, CARD_CITY, CARD_WORLD, CARD_SAND, CARD_WINPROB, CARD_GOLF, CARD_NEXTGAME,
                CARD_HIGHLIGHT, CARD_FPTS, CARD_VISUALIZER, CARD_LIFE, CARD_FLIGHTS,
                // batch 5
                CARD_FLAP, CARD_DIALS, CARD_TERMINAL, CARD_SLOTS, CARD_WEEKS, CARD_EYES, CARD_EIGHTBALL, CARD_PARTY,
                CARD_MAZE, CARD_PET, CARD_SANDTIMER, CARD_LAUNCH, CARD_PLAYOFF, CARD_WAITS, CARD_STOCK, CARD_NEWS,
                CARD_LASTPLAY, CARD_DRIVE, CARD_LOTTO, CARD_PICKEM, CARD_NOISE,
                // Yahoo Fantasy league
                CARD_YSCORES, CARD_YSTAND };
// true for the screens drawn 32 wide x 64 tall (the clock standing on its end)
inline bool isPortraitCard(int k) { return k == CARD_BEER || k == CARD_PCLOCK || k == CARD_HOURGLASS || k == CARD_LAVA; }
// screens that look right either way up (they follow gravity)
inline bool isAnyOrientCard(int k) { return k == CARD_WATER; }

constexpr int PRI_FAV_LIVE = 100, PRI_MEETING_SOON = 90, PRI_FAV_PRE = 60, PRI_FAV_FINAL = 55,
              PRI_MUSIC = 45, PRI_ALL_LIVE = 40, PRI_MEETING_LATER = 35, PRI_FANTASY = 30,
              PRI_TODO = 25, PRI_COUNTDOWN = 22, PRI_ALL_FINAL = 20, PRI_ALL_PRE = 15,
              PRI_HOLIDAY = 95, PRI_AMBIENT = 10;

struct Card {
  CardKind kind = CARD_GAME;
  String key;
  int pri = 0;
  int dwell = 5;
  Game game;          // CARD_GAME
  String title, text; // CARD_FANTASY
  bool live = false;
  // CARD_YAHOO
  String meName, oppName;
  float mePts = 0, oppPts = 0, meProj = 0, oppProj = 0;
  // desk cards
  std::vector<String> items;  // CARD_TODO
  int num = 0;                // CARD_COUNTDOWN days; CARD_HOLIDAY holiday index
  uint32_t color = 0xFFFFFF;
  time_t when = 0, until = 0; // CARD_MEETING start / end
};

bool isFavoriteGame(const Game &g);
int priorityOf(const Game &g, time_t now);
std::vector<Card> buildCards(const std::vector<Game> &games, time_t now, const std::vector<Card> &extra);
std::vector<Card> makePlaylist(const std::vector<Card> &cards);

// ---- curation: which screens fit this moment, and how often
// The rule for one screen: built-in default (playlist.cpp) with the config.json "rotation" override on top.
Settings::RotRule rotationRule(const String &key);
// how many times the screen goes into this round (0 = not now): its weight, if the hour, month and work-hours
// limits allow it now
int rotationWeight(const String &key, time_t now);
// Apply the rules to the card list. favLive: a favourite is playing (filler screens step aside so the game comes
// round more often). meetingSoon: a meeting starts within 10 minutes (no games or fun screens then).
std::vector<Card> curateCards(const std::vector<Card> &cards, time_t now, bool favLive, bool meetingSoon);
// screens that are just filler (ambient animations, fun screens): first to go when something matters
bool isFillerCard(const Card &c);

// "clock:3" -> "clock" so a pinned clock survives playlist rebuilds
String pinKeyOf(const Card &c);
// human label for the phone page: "Clock", "LV @ KC", "AFC WEST standings"...
String cardLabel(const Card &c);

class Rotator {
 public:
  void update(const std::vector<Card> &pl);
  const Card *current();
  void advance();
  bool empty() const { return items.empty(); }
  // jump to the card with this key ("clock" matches any clock slot); false if it isn't in the playlist
  bool select(const String &key);
  const std::vector<Card> &all() const { return items; }

 private:
  std::vector<Card> items;
  size_t i = 0;
};
