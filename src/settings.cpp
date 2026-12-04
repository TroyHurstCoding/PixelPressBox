#include "settings.h"
#include <ArduinoJson.h>
#include <cmath>
#include <SD.h>
#include <SPI.h>
#include "board.h"

Settings CFG;

bool sdBegin() {
  SPI.begin(SD_CLK, SD_MISO, SD_MOSI, SD_CS);
  return SD.begin(SD_CS, SPI, 20000000);
}

static void strList(JsonVariantConst v, std::vector<String> &out) {
  if (!v.is<JsonArrayConst>()) return;
  out.clear();
  for (JsonVariantConst x : v.as<JsonArrayConst>()) out.push_back(x.as<String>());
}

// accepts {"nfl": true, "nba": false} or ["nfl"]
static void leagueFlags(JsonVariantConst v, std::vector<String> &out) {
  if (v.is<JsonArrayConst>()) return strList(v, out);
  if (!v.is<JsonObjectConst>()) return;
  out.clear();
  for (JsonPairConst kv : v.as<JsonObjectConst>())
    if (kv.value().as<bool>()) out.push_back(kv.key().c_str());
}

static void parseSettings(JsonDocument &d, Settings &c);

bool loadSettings(const char *path) {
  File f = SD.open(path);
  if (!f) {
    Serial.println("[cfg] no config.json on SD card, using defaults");
    CFG.favorites = {{"mlb", "LAD"}, {"nfl", "LV"}, {"nba", "LAL"}};
    return false;
  }
  JsonDocument d;
  DeserializationError err = deserializeJson(d, f);
  f.close();
  if (err) {
    Serial.printf("[cfg] config.json error: %s\n", err.c_str());
    return false;
  }
  parseSettings(d, CFG);
  return true;
}

// The parts of the settings file that can change while the clock runs: what's on screen and when. Everything
// else (WiFi, accounts, leagues, panel, time zone...) is read by the network task too and needs a restart.
static const char *const LIVE_KEYS[] = {"brightness", "night", "display", "twelve_hour", "clock", "card_dwell",
                                        "countdowns", "holidays", "rotation", "focus", "cards"};
static bool liveKey(const char *k) {
  for (const char *l : LIVE_KEYS)
    if (!strcmp(k, l)) return true;
  return false;
}
bool settingsLiveOnly(const JsonDocument &oldDoc, const JsonDocument &newDoc) {
  JsonObjectConst o = oldDoc.as<JsonObjectConst>(), n = newDoc.as<JsonObjectConst>();
  auto same = [](JsonVariantConst a, JsonVariantConst b) {
    String sa, sb;
    serializeJson(a, sa);
    serializeJson(b, sb);
    return sa == sb;
  };
  for (JsonPairConst kv : n) {
    const char *k = kv.key().c_str();
    if (same(kv.value(), o[k])) continue;
    if (!strcmp(k, "sound")) {  // volume and quiet-at-night apply live; turning sound on/off needs a restart
      for (JsonPairConst s : kv.value().as<JsonObjectConst>())
        if (strcmp(s.key().c_str(), "volume") && strcmp(s.key().c_str(), "quiet_at_night") &&
            strcmp(s.key().c_str(), "games") &&
            !same(s.value(), o["sound"][s.key().c_str()]))
          return false;
      continue;
    }
    if (!liveKey(k)) return false;
  }
  for (JsonPairConst kv : o)  // a key removed altogether
    if (n[kv.key().c_str()].isNull() && !liveKey(kv.key().c_str())) return false;
  return true;
}

void applySettingsLive(JsonDocument &d) {
  Settings t = CFG;  // parse onto a copy, then take over only the live parts
  parseSettings(d, t);
  Settings &c = CFG;
#define TAKE(f) c.f = t.f;
  PPB_CARD_FLAGS(TAKE)
#undef TAKE
  c.brightness = t.brightness, c.nightStart = t.nightStart, c.nightEnd = t.nightEnd;
  c.nightBrightness = t.nightBrightness, c.nightMode = t.nightMode, c.nightOffsetMin = t.nightOffsetMin;
  c.nightWarm = t.nightWarm, c.transitions = t.transitions, c.twelveHour = t.twelveHour;
  c.clockDwell = t.clockDwell, c.clockEvery = t.clockEvery, c.cardDwell = t.cardDwell;
  c.clockStyle = t.clockStyle, c.portraitClockStyle = t.portraitClockStyle;
  c.countdowns = t.countdowns, c.holidays = t.holidays, c.holidayCountdownDays = t.holidayCountdownDays;
  c.holidaySkip = t.holidaySkip, c.rotation = t.rotation;
  c.focusMinutes = t.focusMinutes, c.breakMinutes = t.breakMinutes;
  c.rainWord = t.rainWord, c.bounceText = t.bounceText;
  c.volume = t.volume, c.quietAtNight = t.quietAtNight, c.gameSounds = t.gameSounds;
}

static void parseSettings(JsonDocument &d, Settings &c) {
  strList(d["leagues"], c.leagues);
  c.favorites.clear();
  for (JsonPairConst kv : d["favorites"].as<JsonObjectConst>())
    for (JsonVariantConst t : kv.value().as<JsonArrayConst>()) c.favorites.push_back({kv.key().c_str(), t.as<String>()});
  leagueFlags(d["show_all"], c.showAll);
  leagueFlags(d["celebrate"], c.celebrate);
  leagueFlags(d["celebrate_all"], c.celebrateAll);
  c.fantasy.clear();
  for (JsonObjectConst p : d["fantasy_players"].as<JsonArrayConst>())
    c.fantasy.push_back({p["name"].as<String>(), p["league"].as<String>(), p["team"].as<String>()});

  c.takeoverMixEvery = d["takeover_mix_every"] | c.takeoverMixEvery;
  c.finalsHours = d["show_finals_hours"] | c.finalsHours;
  c.upcomingHours = d["show_upcoming_hours"] | c.upcomingHours;
  c.dwellFavLive = d["dwell_seconds"]["favorite_live"] | c.dwellFavLive;
  c.dwellDefault = d["dwell_seconds"]["default"] | c.dwellDefault;
  JsonObjectConst p = d["poll_seconds"];
  c.pollLive = p["live"] | c.pollLive;
  c.pollSoon = p["soon"] | c.pollSoon;
  c.pollIdle = p["idle"] | c.pollIdle;
  c.pollOff = p["offseason"] | c.pollOff;
  c.pollFantasy = p["fantasy"] | c.pollFantasy;
  c.pollYahoo = p["yahoo"] | c.pollYahoo;

  c.tz = d["timezone"] | c.tz.c_str();
  c.twelveHour = d["twelve_hour"] | c.twelveHour;
  c.brightness = d["brightness"] | c.brightness;
  c.nightStart = d["night"]["start"] | c.nightStart;
  c.nightEnd = d["night"]["end"] | c.nightEnd;
  c.nightBrightness = d["night"]["brightness"] | c.nightBrightness;
  c.nightMode = d["night"]["mode"] | c.nightMode.c_str();
  c.rotation.clear();
  for (JsonPairConst kv : d["rotation"].as<JsonObjectConst>()) {
    Settings::RotRule r;
    JsonObjectConst o = kv.value();
    r.weight = o["weight"] | -1;
    r.from = o["from"] | -1;
    r.to = o["to"] | -1;
    if (o["at_work"].is<bool>()) r.atWork = o["at_work"].as<bool>() ? 1 : 0;
    for (int m : o["months"].as<JsonArrayConst>())
      if (m >= 1 && m <= 12) r.months |= 1 << (m - 1);
    c.rotation[kv.key().c_str()] = r;
  }
  c.nightOffsetMin = d["night"]["offset_min"] | c.nightOffsetMin;
  c.nightWarm = d["night"]["warm"] | c.nightWarm;
  c.transitions = d["display"]["transitions"] | c.transitions.c_str();

  c.panelDriver = d["panel"]["driver"] | c.panelDriver.c_str();
  c.swapGreenBlue = d["panel"]["swap_green_blue"] | c.swapGreenBlue;
  c.clkPhase = d["panel"]["clk_phase"] | c.clkPhase;
  c.panelFlip = d["panel"]["flip"] | c.panelFlip;
  c.panelRefresh = std::max(30, std::min(240, (int)(d["panel"]["refresh"] | c.panelRefresh)));

  c.soundOn = d["sound"]["enabled"] | c.soundOn;
  c.volume = d["sound"]["volume"] | c.volume;
  c.quietAtNight = d["sound"]["quiet_at_night"] | c.quietAtNight;
  c.gameSounds = d["sound"]["games"] | c.gameSounds;

  // desk clock
  c.clockDwell = d["clock"]["dwell"] | c.clockDwell;
  c.clockEvery = d["clock"]["every"] | c.clockEvery;
  c.cardDwell = d["card_dwell"] | c.cardDwell;
  c.sports = d["sports"] | c.sports.c_str();
  JsonObjectConst w = d["weather"];
  c.lat = w["lat"] | c.lat;
  c.lon = w["lon"] | c.lon;
  c.fahrenheit = String(w["units"] | "F") != "C";
  c.pollWeather = w["poll"] | c.pollWeather;
  JsonObjectConst o = d["outlook"];
  c.msClientId = o["client_id"] | "";
  c.msTenant = o["tenant"] | c.msTenant.c_str();
  c.msClientId.trim();
  c.msTenant.trim();
  if (!c.msTenant.length()) c.msTenant = "organizations";
  c.msTodo = o["sync_tasks"] | c.msTodo;
  c.msFlaggedMail = o["flagged_email"] | c.msFlaggedMail;
  c.chimeMinutes = o["chime_minutes"] | c.chimeMinutes;
  c.meetingSoonMinutes = o["soon_minutes"] | c.meetingSoonMinutes;
  c.busyLight = o["busy_light"] | c.busyLight;
  c.pollCalendar = o["poll"] | c.pollCalendar;
  c.spClientId = d["spotify"]["client_id"] | "";
  c.spSecret = d["spotify"]["client_secret"] | "";
  c.spRefresh = d["spotify"]["refresh_token"] | "";
  c.focusMinutes = d["focus"]["minutes"] | c.focusMinutes;
  c.breakMinutes = d["focus"]["break"] | c.breakMinutes;
  c.countdowns.clear();
  for (JsonObjectConst cd : d["countdowns"].as<JsonArrayConst>()) {
    Countdown x;
    x.name = cd["name"] | "";
    x.name.toUpperCase();
    const char *date = cd["date"] | "";
    if (!x.name.length()) continue;
    if (sscanf(date, "%d-%d-%d", &x.year, &x.month, &x.day) != 3) {
      x.year = 0;  // "MM-DD" = every year
      if (sscanf(date, "%d-%d", &x.month, &x.day) != 2) continue;
    }
    String col = cd["color"] | "#FFC000";
    if (col.startsWith("#")) col = col.substring(1);
    x.color = strtoul(col.c_str(), nullptr, 16);
    c.countdowns.push_back(x);
  }

  JsonObjectConst hol = d["holidays"];
  c.holidays = hol["show"] | c.holidays.c_str();
  c.holidayCountdownDays = hol["countdown_days"] | c.holidayCountdownDays;
  c.holidaySkip.clear();
  for (JsonVariantConst s : hol["skip"].as<JsonArrayConst>()) c.holidaySkip.push_back(s.as<String>());
  JsonObjectConst cards = d["cards"];
  c.cardSunMoon = cards["sun_moon"] | c.cardSunMoon;
  c.cardProgress = cards["date_progress"] | c.cardProgress;
  c.cardWeather = cards["weather_details"] | c.cardWeather;
  c.cardStandings = cards["standings"] | c.cardStandings;
  c.cardHistory = cards["on_this_day"] | c.cardHistory;
  c.cardWord = cards["word_of_the_day"] | c.cardWord;
  c.cardJoke = cards["dad_jokes"] | c.cardJoke;
  c.cardTetris = cards["tetris_clock"] | c.cardTetris;
  c.cardRain = cards["digital_rain"] | c.cardRain;
  c.rainWord = cards["rain_word"] | "";
  c.rainWord.toUpperCase();
  c.cardFire = cards["fireplace"] | c.cardFire;
  c.cardBounce = cards["bouncing_logo"] | c.cardBounce;
  c.bounceText = cards["bounce_text"] | c.bounceText.c_str();
  c.cardSnake = cards["snake"] | c.cardSnake;
  c.cardBreakout = cards["breakout"] | c.cardBreakout;
  c.cardImages = cards["images"] | c.cardImages;
  c.cardNixie = cards["nixie_clock"] | c.cardNixie;
  c.cardBigClock = cards["big_clock"] | c.cardBigClock;
  c.cardWordClock = cards["word_clock"] | c.cardWordClock;
  c.portraitClockStyle = d["clock"]["portrait_style"] | c.portraitClockStyle.c_str();
  c.clockStyle = d["clock"]["style"] | c.clockStyle.c_str();
  c.historyGentle = cards["on_this_day_gentle"] | c.historyGentle;
  c.teamsPresence = d["outlook"]["teams_presence"] | c.teamsPresence;
  c.updatePassword = d["update_password"] | c.updatePassword.c_str();
  c.updatePassword.trim();
  if (!c.updatePassword.length()) c.updatePassword = "pixelpressbox";  // never leave the upload page open
  c.autoUpdate = d["auto_update"]["enabled"] | c.autoUpdate;
  c.autoUpdateHour = d["auto_update"]["hour"] | c.autoUpdateHour;
  c.autoUpdateManifest = d["auto_update"]["manifest"] | c.autoUpdateManifest.c_str();
  c.cardAquarium = cards["aquarium"] | c.cardAquarium;
  c.cardPendulum = cards["double_pendulum"] | c.cardPendulum;
  c.cardCradle = cards["newtons_cradle"] | c.cardCradle;
  c.cardWater = cards["water"] | c.cardWater;
  c.cardBeer = cards["beer"] | c.cardBeer;
  c.cardPClock = cards["portrait_clock"] | c.cardPClock;
  c.cardHourglass = cards["hourglass"] | c.cardHourglass;
  c.cardLava = cards["lava_lamp"] | c.cardLava;
  c.cardTrivia = cards["trivia"] | c.cardTrivia;
  c.cardFacts = cards["facts_quotes"] | c.cardFacts;
  c.cardBillboard = cards["billboard"] | c.cardBillboard;
  c.cardFlyW = cards["fly_the_w"] | c.cardFlyW;
  c.cardIss = cards["iss_map"] | c.cardIss;
  c.cardPlanets = cards["planets"] | c.cardPlanets;
  c.cardNationalDay = cards["national_day"] | c.cardNationalDay;
  c.cardSurf = cards["surf"] | c.cardSurf;
  c.cardHackerNews = cards["hacker_news"] | c.cardHackerNews;
  // batch 4
  c.cardBinary = cards["binary_clock"] | c.cardBinary;
  c.cardSunArc = cards["sun_clock"] | c.cardSunArc;
  c.cardCity = cards["city_clock"] | c.cardCity;
  c.cardWorld = cards["world_clock"] | c.cardWorld;
  c.cardSand = cards["sand_clock"] | c.cardSand;
  c.cardWinProb = cards["win_probability"] | c.cardWinProb;
  c.cardGolf = cards["golf"] | c.cardGolf;
  c.cardNextGame = cards["next_game"] | c.cardNextGame;
  c.cardHighlights = cards["top_performers"] | c.cardHighlights;
  c.cardVisualizer = cards["visualizer"] | c.cardVisualizer;
  c.cardLife = cards["game_of_life"] | c.cardLife;
  c.cardFlights = cards["planes"] | c.cardFlights;
  c.cardFpts = cards["fantasy_points"] | c.cardFpts;
  c.cardYahooMatchup = cards["yahoo_matchup"] | c.cardYahooMatchup;
  c.cardYahooScores = cards["yahoo_scoreboard"] | c.cardYahooScores;
  c.cardYahooStandings = cards["yahoo_standings"] | c.cardYahooStandings;
  if (d["world_clocks"].is<JsonArrayConst>()) {
    c.worldClocks.clear();
    for (JsonObjectConst w : d["world_clocks"].as<JsonArrayConst>()) {
      WorldCity wc;
      wc.name = w["name"] | "";
      wc.utcMin = (int)lroundf((w["utc"] | 0.0f) * 60);
      wc.dst = w["dst"] | "";
      wc.dst.toLowerCase();
      if (wc.name.length()) c.worldClocks.push_back(wc);
    }
  }
  c.clapControl = d["mic"]["clap_control"] | c.clapControl;
  String sens = d["mic"]["sensitivity"] | "high";
  c.micGain = sens == "low" ? 0x16 : sens == "medium" ? 0x18 : sens == "max" ? 0x1C : 0x1A;
  c.micReact = d["mic"]["react"] | c.micReact;
  c.micCal = std::max(-30.0f, std::min(30.0f, d["mic"]["meter_offset"] | c.micCal));
  c.flightRadiusKm = d["planes"]["radius_km"] | c.flightRadiusKm;
  c.golfTour = d["golf"]["tour"] | c.golfTour.c_str();
  JsonObjectConst fp = d["fantasy_points"];
  c.fptsMe = fp["me"] | c.fptsMe.c_str();
  c.fptsOpp = fp["opp"] | c.fptsOpp.c_str();
  c.fptsWeek = fp["week"] | 0;
  c.fptsPlayers.clear();
  for (JsonObjectConst pl : fp["players"].as<JsonArrayConst>()) {
    FptsPlayer x;
    x.id = pl["id"] | "";
    x.name = pl["name"] | "";
    x.pos = pl["pos"] | "";
    x.pos.toUpperCase();
    if (x.pos == "DEF" || x.pos == "D/ST" || x.pos == "D") x.pos = "DST";
    x.team = pl["team"] | "";
    x.team.toUpperCase();
    x.side = String(pl["side"] | "me") == "opp" ? 1 : 0;
    if (x.name.length() && x.team.length()) c.fptsPlayers.push_back(x);
  }
  c.fptsRules.clear();
  for (JsonPairConst kv : fp["scoring"].as<JsonObjectConst>())
    if (kv.value().is<float>() || kv.value().is<int>()) c.fptsRules.push_back({kv.key().c_str(), kv.value().as<float>()});
  c.fptsDstTiers.clear();
  for (JsonArrayConst t : fp["dst_points_allowed"].as<JsonArrayConst>())
    if (t.size() == 2) c.fptsDstTiers.push_back({t[0].as<int>(), t[1].as<float>()});
  // ---- batch 5
  c.cardFlap = cards["split_flap_clock"] | c.cardFlap;
  c.cardDials = cards["dials_clock"] | c.cardDials;
  c.cardTerminal = cards["terminal_clock"] | c.cardTerminal;
  c.cardSlots = cards["slot_clock"] | c.cardSlots;
  c.cardWeeks = cards["life_in_weeks"] | c.cardWeeks;
  c.cardEyes = cards["robot_eyes"] | c.cardEyes;
  c.cardEightBall = cards["fortune_ball"] | c.cardEightBall;
  c.cardParty = cards["party_tools"] | c.cardParty;
  c.cardMaze = cards["maze"] | c.cardMaze;
  c.cardPet = cards["pet"] | c.cardPet;
  c.cardLaunch = cards["launches"] | c.cardLaunch;
  c.cardPlayoff = cards["playoff_race"] | c.cardPlayoff;
  c.cardWaits = cards["ride_waits"] | c.cardWaits;
  c.cardStocks = cards["stocks"] | c.cardStocks;
  c.cardNews = cards["news_alerts"] | c.cardNews;
  c.cardLastPlay = cards["last_play"] | c.cardLastPlay;
  c.cardDrive = cards["drive_time"] | c.cardDrive;
  c.cardLotto = cards["powerball"] | c.cardLotto;
  c.cardPickem = cards["pickem"] | c.cardPickem;
  c.cardNoise = cards["noise_meter"] | c.cardNoise;
  c.flapSound = cards["split_flap_sound"] | c.flapSound;
  JsonObjectConst lw = d["life_in_weeks"];
  String born = lw["birthday"] | "";        // "1994-07-12"
  if (born.length() >= 10) {
    c.birthYear = born.substring(0, 4).toInt();
    c.birthMonth = born.substring(5, 7).toInt();
    c.birthDay = born.substring(8, 10).toInt();
  }
  c.lifeYears = lw["years"] | c.lifeYears;
  c.parkId = d["ride_waits"]["park_id"] | c.parkId.c_str();
  c.parkName = d["ride_waits"]["park_name"] | c.parkName.c_str();
  c.parkName.toUpperCase();
  if (d["stocks"].is<JsonArrayConst>()) {
    c.stocks.clear();
    for (JsonVariantConst s : d["stocks"].as<JsonArrayConst>()) {
      String sym = s.as<const char *>() ? s.as<const char *>() : "";
      sym.trim();
      sym.toUpperCase();
      if (sym.length() && c.stocks.size() < 12 && !Settings::has(c.stocks, sym)) c.stocks.push_back(sym);
    }
  }
  JsonObjectConst na = d["news_alerts"];
  c.newsAlerts = na["banners"] | c.newsAlerts;
  c.newsSound = na["sound"] | c.newsSound;
  c.newsFavorites = na["favorites"] | c.newsFavorites;
  c.newsFantasy = na["fantasy_players"] | c.newsFantasy;
  if (na["keywords"].is<JsonArrayConst>()) {
    c.newsKeywords.clear();
    for (JsonVariantConst k : na["keywords"].as<JsonArrayConst>()) {
      String w = k.as<const char *>() ? k.as<const char *>() : "";
      w.trim();
      w.toLowerCase();
      if (w.length()) c.newsKeywords.push_back(w);
    }
  }
  if (na["leagues"].is<JsonArrayConst>()) {
    c.newsLeagues.clear();
    for (JsonVariantConst k : na["leagues"].as<JsonArrayConst>()) {
      String w = k.as<const char *>() ? k.as<const char *>() : "";
      w.toLowerCase();
      if (w.length()) c.newsLeagues.push_back(w);
    }
  } else if (na["leagues"].is<JsonObjectConst>()) {  // the phone page's league chips: {"nfl":true,"nba":false}
    c.newsLeagues.clear();
    for (JsonPairConst kv : na["leagues"].as<JsonObjectConst>())
      if (kv.value().as<bool>()) c.newsLeagues.push_back(kv.key().c_str());
  }
  c.newsQuietStart = na["quiet_from"] | c.newsQuietStart;
  c.newsQuietEnd = na["quiet_to"] | c.newsQuietEnd;
  JsonObjectConst dt = d["drive_time"];
  c.tomtomKey = dt["tomtom_key"] | "";
  c.driveLabel = dt["label"] | c.driveLabel.c_str();
  c.driveLabel.toUpperCase();
  c.driveAddress = dt["address"] | "";
  c.driveAddress.trim();
  c.driveLat = dt["lat"] | 0.0f;
  c.driveLon = dt["lon"] | 0.0f;
  c.driveFromAddress = dt["from_address"] | "";
  c.driveFromAddress.trim();
  c.driveFromLat = dt["from_lat"] | 0.0f;
  c.driveFromLon = dt["from_lon"] | 0.0f;
  c.driveFrom = dt["from_hour"] | c.driveFrom;
  c.driveTo = dt["to_hour"] | c.driveTo;
  c.pickem.clear();
  for (JsonObjectConst p : d["pickem"]["picks"].as<JsonArrayConst>()) {
    PickemPick x;
    x.league = p["league"] | "nfl";
    x.gameId = p["game"] | "";
    x.pick = p["pick"] | "";
    x.pick.toUpperCase();
    if (x.gameId.length() && x.pick.length()) c.pickem.push_back(x);
  }
  if (d["billboard_years"].is<JsonArrayConst>()) {
    c.billboardYears.clear();
    for (JsonVariantConst y : d["billboard_years"].as<JsonArrayConst>()) c.billboardYears.push_back(y.as<int>());
  }
  c.surfName = d["surf"]["name"] | c.surfName.c_str();
  c.surfName.toUpperCase();
  c.surfLat = d["surf"]["lat"] | c.surfLat;
  c.surfLon = d["surf"]["lon"] | c.surfLon;
  c.orientation = d["motion"]["orientation"] | c.orientation.c_str();
  c.accelMirror = d["motion"]["mirror"] | c.accelMirror;
  c.accelMount = d["motion"]["mount"] | c.accelMount.c_str();
  c.accelTaps = d["motion"]["taps"] | c.accelTaps;
  c.tapForce = d["motion"]["tap_force"] | c.tapForce.c_str();
  c.flatSleep = d["motion"]["flat_sleep"] | c.flatSleep;
  c.pitchInvert = d["motion"]["pitch_invert"] | c.pitchInvert;
  c.ufc = d["ufc"]["show"] | c.ufc;
  c.ufcDays = d["ufc"]["days_ahead"] | c.ufcDays;

  c.yClientId = d["yahoo"]["client_id"] | "";
  c.ySecret = d["yahoo"]["client_secret"] | "";
  c.yRefresh = d["yahoo"]["refresh_token"] | "";
  c.yTeamKey = d["yahoo"]["team_key"] | "";
  c.yRedirect = d["yahoo"]["redirect_uri"] | "oob";
}

String readConfigText(const char *path) {
  File f = SD.open(path);
  if (!f) return "{}";
  String s = f.readString();
  f.close();
  return s;
}

bool writeConfigText(const String &json, const char *path) {
  JsonDocument test;
  if (deserializeJson(test, json)) return false;  // refuse to save broken JSON
  File f = SD.open(path, FILE_WRITE);
  if (!f) return false;
  f.print(json);
  f.close();
  return true;
}
