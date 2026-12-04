// webpage.h - the phone page served at http://pixelpressbox.local (one file: HTML + CSS + JS, kept in flash).
// Tabs: Home (live picture of the panel, quick actions, to-dos), Screens (what rotates and when, play), Settings
// (searchable), System (WiFi, accounts, motion, firmware, the raw settings file). It reads /config (the SD card's
// config.json) and posts the whole file back to /save: changes to screens, brightness, night or the clock apply
// at once, anything else restarts the clock. Keys it doesn't show are kept as they were.
// Preview on a computer: python3 tools/preview_page.py
#pragma once
#include <Arduino.h>

static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><meta name="theme-color" content="#0e1014">
<title>PixelPressbox</title>
<style>
:root{--bg:#0e1014;--card:#171a21;--line:#262a34;--tx:#eef0f4;--mut:#8b93a3;--acc:#ffc000;--ok:#2fbf71;--bad:#e5484d}
*{box-sizing:border-box}html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--tx);font:16px/1.4 -apple-system,system-ui,"Segoe UI",Roboto,sans-serif;padding:0 0 calc(80px + env(safe-area-inset-bottom))}
header{position:sticky;top:0;z-index:5;background:rgba(14,16,20,.94);backdrop-filter:blur(8px);padding:12px 16px 9px;border-bottom:1px solid var(--line)}
h1{font-size:18px;margin:0;letter-spacing:.3px}h1 b{color:var(--acc)}
#st{color:var(--mut);font-size:13px;margin-top:2px;min-height:18px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
main{max-width:640px;margin:0 auto;padding:12px 16px}
section{display:none}section.on{display:block}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px;margin-bottom:12px}
.card h2,summary{font-size:15px;font-weight:600;margin:0 0 10px}
.card h2 small{font-weight:400;color:var(--mut);font-size:13px;margin-left:6px}
details.card{padding:0}details.card>summary{padding:14px;margin:0;cursor:pointer;list-style:none;display:flex;justify-content:space-between;align-items:center}
details.card>summary::-webkit-details-marker{display:none}details.card>summary:after{content:"+";color:var(--mut);font-size:20px;line-height:1}
details[open].card>summary:after{content:"\2212"}details.card>.in{padding:0 14px 6px}
.f{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:10px 0;border-top:1px solid var(--line)}
.f>span{flex:1;min-width:0}.f small{display:block;color:var(--mut);font-size:12.5px;margin-top:2px}
select,input[type=text],input[type=number],input[type=password],input[type=search],textarea{background:#0c0e12;color:var(--tx);border:1px solid var(--line);border-radius:10px;padding:9px 10px;font:inherit;max-width:100%}
select{min-width:120px}.f input[type=text],.f input[type=number]{width:150px}
input[type=range]{width:150px;accent-color:var(--acc)}
input[type=search]{width:100%;margin-bottom:10px}
.sw{position:relative;width:48px;height:28px;flex:none}.sw input{opacity:0;width:100%;height:100%;margin:0;position:absolute;z-index:1;cursor:pointer}
.sw i{position:absolute;inset:0;background:#3a3f4b;border-radius:14px;transition:.15s}.sw i:after{content:"";position:absolute;width:22px;height:22px;left:3px;top:3px;background:#fff;border-radius:50%;transition:.15s}
.sw input:checked+i{background:var(--ok)}.sw input:checked+i:after{left:23px}.sw input:focus-visible+i{outline:2px solid var(--acc)}
button,.btn{background:#252933;color:var(--tx);border:1px solid var(--line);border-radius:10px;padding:11px 12px;font:inherit;font-weight:600;cursor:pointer;text-decoration:none;display:inline-block;text-align:center}
button:active{transform:scale(.97)}button.p{background:var(--acc);border-color:var(--acc);color:#111}button.r{background:var(--bad);border-color:var(--bad)}
button.on{outline:2px solid var(--acc);outline-offset:-2px}button:disabled{opacity:.5}button.s{padding:7px 11px;font-size:14px}
.g{display:grid;grid-template-columns:repeat(auto-fill,minmax(96px,1fr));gap:8px}.g2{display:grid;grid-template-columns:1fr 1fr;gap:8px}.g3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px}
.seg{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;gap:0;border:1px solid var(--line);border-radius:10px;overflow:hidden}
.seg button{border:0;border-radius:0;background:#1d2029;font-weight:500}.seg button+button{border-left:1px solid var(--line)}
.lbl{color:var(--mut);font-size:12.5px;text-transform:uppercase;letter-spacing:.6px;margin:12px 0 6px}
.chips{display:flex;flex-wrap:wrap;gap:8px;padding:6px 0 10px}
.chip{position:relative}.chip input{position:absolute;opacity:0;inset:0;width:100%;height:100%;margin:0;cursor:pointer}
.chip span{display:block;padding:8px 12px;border-radius:20px;border:1px solid var(--line);color:var(--mut);font-size:14px}
.chip input:checked+span{background:rgba(255,192,0,.14);border-color:var(--acc);color:var(--tx)}.chip input:focus-visible+span{outline:2px solid var(--acc)}
.sub{color:var(--mut);font-size:12.5px;margin:12px 0 2px;text-transform:uppercase;letter-spacing:.6px}
.rowl{display:flex;gap:6px;padding:6px 0;align-items:center}.rowl input[type=text]{flex:1;min-width:0;width:auto}.rowl select{min-width:0}.rowl button{padding:8px 11px}
input[type=color]{width:40px;height:38px;padding:2px;border:1px solid var(--line);border-radius:10px;background:#0c0e12}
ul{list-style:none;margin:0;padding:0}li{display:flex;align-items:center;gap:10px;padding:9px 0;border-top:1px solid var(--line)}li span{flex:1;min-width:0;overflow-wrap:anywhere}li.d span{text-decoration:line-through;color:var(--mut)}
li input[type=checkbox]{width:22px;height:22px;accent-color:var(--ok)}li button{padding:6px 11px}
nav{position:fixed;left:0;right:0;bottom:0;z-index:6;display:flex;background:#12151b;border-top:1px solid var(--line);padding-bottom:env(safe-area-inset-bottom)}
nav button{flex:1;background:none;border:0;border-radius:0;color:var(--mut);padding:14px 4px;font-size:13px;font-weight:600}nav button.on{color:var(--acc);outline:0;box-shadow:inset 0 2px var(--acc)}
#bar{position:fixed;left:0;right:0;bottom:calc(50px + env(safe-area-inset-bottom));z-index:6;padding:10px 16px;background:linear-gradient(transparent,var(--bg) 40%);display:none}
#bar button{width:100%;max-width:608px;display:block;margin:0 auto}
textarea{width:100%;height:46vh;font:13px ui-monospace,Menlo,monospace}
.mut{color:var(--mut);font-size:13px}
/* the live panel */
.panel{background:#050608;border-radius:10px;padding:8px;touch-action:manipulation;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none;cursor:pointer}
#cv{display:block;width:100%;height:auto;margin:0 auto;image-rendering:pixelated}#cv.tall{width:45%}
.pin{color:var(--acc);font-size:13.5px;margin:10px 0 0;display:flex;align-items:center;gap:8px;justify-content:space-between}
/* screens list */
.sr{display:flex;align-items:center;gap:10px;padding:9px 0;border-top:1px solid var(--line)}
.sr>span{flex:1;min-width:0}.sr small{display:block;color:var(--mut);font-size:12.5px}
.sr select{min-width:0;width:118px;padding:7px 8px;font-size:14px}
.hide{display:none!important}
</style></head><body>
<header><h1>Pixel<b>Pressbox</b></h1><div id="st">Connecting...</div></header>
<main>
<section id="t0" class="on">
 <div class="card"><div class="panel" id="pv" role="button" aria-label="The clock's screen. Tap for the next screen, hold to keep this one"><canvas id="cv" width="384" height="192"></canvas></div>
  <p class="mut" id="cvh" style="margin:8px 0 0">Tap the picture for the next screen. Hold it to keep this one on.</p>
  <div class="pin" id="pn" style="display:none"><span id="pnt"></span><button class="s" data-go="/pin?k=">Rotate all</button></div></div>
 <div class="card">
  <div class="g3"><button class="p" data-go="/next">Next</button><button id="keep" data-go="/pin?k=__current__">Keep this</button><button data-go="/favs">Favorites</button></div>
  <div class="lbl">Focus timer</div><div class="seg"><button data-go="/focus?m=25">25 min</button><button data-go="/focus?m=50">50 min</button><button data-go="/focus?m=0">Stop</button></div>
  <div class="lbl">Busy light</div><div class="seg"><button data-go="/busy?m=0">Auto</button><button data-go="/busy?m=1">Busy</button><button data-go="/busy?m=2">Free</button></div></div>
 <div class="card"><h2>To-do</h2>
  <form id="tf" class="rowl"><input type="text" id="nt" placeholder="Add a to-do" maxlength="80" aria-label="New to-do"><button class="p">Add</button></form>
  <ul id="tl"></ul><button class="s" data-go="/todo/clear" style="margin-top:10px">Clear finished</button></div>
 <div class="card hide" id="dc"><h2>Drive time</h2><p id="dv" class="mut">Checking...</p>
  <div class="g2"><button data-go="/jump?k=drive">Show on clock</button><button id="dr">Check now</button></div></div>
</section>
<section id="t1">
 <div class="card"><h2>Screens<small>on/off and when they come round</small></h2>
  <input type="search" id="sq" placeholder="Find a screen" aria-label="Find a screen">
  <div id="scr"><p class="mut">Loading...</p></div></div>
 <div class="card"><h2>Play</h2><div class="g" id="games"></div>
  <div class="g2" style="margin-top:8px"><button data-go="/game?g=99">Games menu</button><button data-go="/game?g=-1">Stop game</button></div>
  <p class="mut">Tilt to play, tap the case for actions, double tap to quit. Shake the clock for the menu.</p>
  <div class="lbl">Sand timer</div>
  <div class="g3"><button id="sm">− 15 s</button><button id="sv5" disabled style="font-size:20px">1:00</button><button id="sp">+ 15 s</button></div>
  <div class="g2" style="margin-top:8px"><button class="p" id="ss">Start</button><button data-go="/sand?s=0">Stop</button></div>
  <div class="lbl">Sounds</div><div class="g" id="snd"><span class="mut">No sounds on the card</span></div></div>
</section>
<section id="t2"><input type="search" id="fq" placeholder="Search settings" aria-label="Search settings"><div id="form"><div class="card mut">Loading settings...</div></div></section>
<section id="t3">
 <div class="card"><h2>WiFi</h2><p class="mut" id="wc"></p><ul id="wl"></ul>
  <div class="sub">Add another network</div>
  <form id="wf"><div class="rowl"><input type="text" id="ws" placeholder="Network name" maxlength="32" autocapitalize="off" autocorrect="off" aria-label="Network name"></div>
  <div class="rowl"><input type="password" id="wp" placeholder="Password" maxlength="64" style="flex:1" aria-label="Password"><button class="p">Save</button></div></form>
  <p class="mut">The clock remembers up to 8 networks and joins whichever is in range, strongest first.</p></div>
 <div class="card"><h2>Outlook calendar</h2><p class="mut" id="ms"></p><div class="g2"><button data-go="/ms/login">Sign in</button><button data-go="/ms/logout">Sign out</button></div></div>
 <details class="card"><summary>Accounts &amp; keys</summary><div class="in" id="acct"></div></details>
 <details class="card"><summary>Motion sensor</summary><div class="in"><p class="mut" id="mo">Checking...</p>
  <div id="mv" style="display:none"><div class="f"><span>The clock thinks it is</span><b id="m1"></b></div>
  <div class="f"><span>Gravity on screen<small>right, down, toward you</small></span><span id="m2" style="flex:none"></span></div>
  <div class="f"><span>Sensor reading<small>x, y, z as the chip reports them</small></span><span id="m3" style="flex:none"></span></div>
  <div class="sub">Calibrate the mounting</div>
  <p class="mut">Do this once if the screen turns the wrong way. 1: stand the clock straight upright, wide, and press the first button. 2: lay it on its back, screen facing up, and press the second.</p>
  <div class="g2"><button data-cal="1">1. Standing upright</button><button data-cal="2">2. On its back</button></div>
  <button data-cal="0" style="margin:8px 0;width:100%">Forget calibration</button></div><div id="motf"></div></div></details>
 <details class="card"><summary>Display panel</summary><div class="in" id="panf"></div></details>
 <div class="card"><h2>Firmware</h2><p class="mut" id="fw"></p>
  <div class="g2"><button id="cu">Check for update</button><a class="btn" href="/update">Upload a file</a></div>
  <div id="updf"></div>
  <button data-go="/restart" style="margin-top:8px;width:100%">Restart the clock</button></div>
 <details class="card"><summary>Edit the settings file</summary><div class="in"><p class="mut">Everything, including the rarely changed options. Saving restarts the clock.</p>
  <textarea id="raw" spellcheck="false" aria-label="Settings file"></textarea><button class="p" id="rs" style="margin:8px 0 10px">Save file &amp; restart</button></div></details>
</section>
</main>
<div id="bar"><button class="p" id="sv">Save</button></div>
<nav><button class="on">Home</button><button>Screens</button><button>Settings</button><button>System</button></nav>
<script>
const $=i=>document.getElementById(i),E=(t,p,...k)=>{const e=Object.assign(document.createElement(t),p||{});k.forEach(c=>e.append(c));return e};
let cfg=null,tab=0;
const H={};for(let h=0;h<24;h++)H[h]=(h%12||12)+(h<12?' AM':' PM');
const TZ={'PST8PDT,M3.2.0,M11.1.0':'Pacific','MST7MDT,M3.2.0,M11.1.0':'Mountain','MST7':'Arizona','CST6CDT,M3.2.0,M11.1.0':'Central','EST5EDT,M3.2.0,M11.1.0':'Eastern','AKST9AKDT,M3.2.0,M11.1.0':'Alaska','HST10':'Hawaii','GMT0BST,M3.5.0/1,M10.5.0':'UK','CET-1CEST,M3.5.0,M10.5.0/3':'Central Europe','IST-5:30':'India','JST-9':'Japan','AEST-10AEDT,M10.1.0,M4.1.0/3':'Sydney'};
const LG={nfl:'NFL',nba:'NBA',mlb:'MLB'};
// [path, label, type, options/min, max, hint]
const S=[
['Clock & display',[
 ['clock.style','Clock face','sel',{classic:'Classic',big:'Big digits',nixie:'Nixie tubes',words:'Words',tetris:'Tetris'}],
 ['clock.portrait_style','Clock face standing tall','sel',{stacked:'Stacked digits',analog:'Analog'}],
 ['twelve_hour','Time format','sel',{true:'12-hour',false:'24-hour'}],
 ['timezone','Time zone','sel',TZ,0,'Changing it restarts the clock'],
 ['brightness','Brightness','rng',10,255],
 ['display.transitions','Between screens','sel',{fade:'Fade',slide:'Slide',off:'Cut (no animation)'}],
 ['clock.dwell','Clock stays up for','sel',{10:'10 seconds',20:'20 seconds',30:'30 seconds',60:'1 minute',120:'2 minutes'},0,'A little longer when not much else is on'],
 ['card_dwell','Other screens stay for','sel',{5:'5 seconds',7:'7 seconds',10:'10 seconds',15:'15 seconds',30:'30 seconds'}],
 ['clock.every','Show the clock','sel',{1:'After every screen',2:'Every 2 screens',3:'Every 3 screens',5:'Every 5 screens'}]]],
['Night',[
 ['night.mode','Dim the screen','sel',{sun:'After sunset, until sunrise',hours:'At set hours'},0,'Sunset needs your town under Weather'],
 ['night.offset_min','Fully dim','sel',{0:'At sunset',15:'15 min after sunset',30:'30 min after sunset',60:'1 hour after sunset'}],
 ['night.brightness','Night brightness','rng',0,120],
 ['night.warm','Warm colours at night','swon',0,0,'Less blue light after dark'],
 ['night.start','Quiet hours from','sel',H,0,'The clock shows just the time; with "At set hours" it also dims'],['night.end','Quiet hours until','sel',H],
 ['sound.quiet_at_night','No sounds at night','sw']]],
['Weather',[
 ['weather.units','Temperature','sel',{F:'Fahrenheit',C:'Celsius'}],
 ['weather.lat','Latitude','num',0,0,'Your town, e.g. 34.05'],['weather.lon','Longitude','num',0,0,'West is negative, e.g. -118.24']]],
['Sports & fantasy',[
 ['sports','Show games','sel',{all:'All chosen leagues',favorites:'My teams only',off:'No sports'}],
 ['favorites.nfl','My NFL teams','lst',0,0,'Abbreviations, e.g. LV, KC'],['favorites.nba','My NBA teams','lst'],['favorites.mlb','My MLB teams','lst'],
 ['show_all','Show every game in','lgs'],['celebrate','Celebrate my teams scoring in','lgs'],
 ['ufc.show','Next UFC event','sw'],['cards.standings','Standings','sw'],
 ['fantasy_players','Stat lines to follow (any league)','fan'],
 ['fantasy_points','Fantasy football','fpts'],
 ['pickem.picks',"Pick'em",'pick'],
 ['news_alerts.banners','Drop-down news alerts','sw',0,0,'A banner slides over the screen for breaking news'],
 ['news_alerts.sound','Alert sound','sw'],
 ['news_alerts.favorites','Alerts for my teams','sw'],['news_alerts.fantasy_players','Alerts for my fantasy players','sw'],
 ['news_alerts.leagues','Leagues to watch','lgs'],
 ['news_alerts.keywords','Words that matter','kws',0,0,'With a team or player of yours, e.g. trade, injury, out'],
 ['news_alerts.quiet_from','No banners from','sel',H],['news_alerts.quiet_to','Until','sel',H]]],
['Work & focus',[
 ['outlook.busy_light','Busy light during meetings','sw'],['outlook.teams_presence','Use Teams status','sw'],['outlook.flagged_email','Flagged emails as to-dos','sw'],
 ['outlook.sync_tasks','Sync Microsoft To Do','sw'],
 ['outlook.chime_minutes','Meeting chime','sel',{0:'Off',1:'1 minute before',2:'2 minutes before',5:'5 minutes before',10:'10 minutes before'}],
 ['focus.minutes','Focus session','sel',{15:'15 minutes',25:'25 minutes',45:'45 minutes',50:'50 minutes',60:'1 hour'}],
 ['focus.break','Break after','sel',{0:'No break',5:'5 minutes',10:'10 minutes',15:'15 minutes'}],
 ['countdowns','Countdowns','cds'],
 ['drive_time.address','Drive time: destination','txl',0,0,'Address with city or ZIP, e.g. 100 Main St, Burbank CA'],
 ['drive_time.from_address','Drive time: starting point','txl',0,0,'Where the clock sits, e.g. your office. Blank = the latitude/longitude under Weather'],
 ['drive_time.label','Drive time label','txt'],
 ['drive_time.from_hour','Drive time shown more often from','sel',H,0,'Your usual leaving time, e.g. 4 PM for the drive home'],['drive_time.to_hour','Until','sel',H],
 ['stocks','Stocks','stk']]],
['Sound',[
 ['sound.enabled','Sound','sw'],['sound.volume','Volume','rng',0,21],
 ['sound.games','Game sounds','swon',0,0,'Blips, bounces and crashes while you play'],
 ['mic.clap_control','Clap twice for the next screen','sw',0,0,'Uses the built-in microphones'],
 ['mic.sensitivity','Microphone sensitivity','sel',{low:'Low',medium:'Medium',high:'High',max:'Very high'}],
 ['mic.react','Screens react to loud sounds','swon',0,0,'The pet, robot eyes and aquarium fish jump at a bang or a shout'],
 ['mic.meter_offset','Noise meter correction (dB)','num',0,0,'Add or subtract to match a sound meter app; 0 = as built']]],
['Screen extras',[
 ['cards.bounce_text','Bouncing logo text','txt'],
 ['cards.rain_word','Word hidden in the rain','txt'],
 ['cards.split_flap_sound','Split-flap clicks','sw',0,0,'When the minute flips (if sound is on)'],
 ['life_in_weeks.birthday','Birthday (life in weeks)','date'],
 ['ride_waits.park_id','Park for ride waits','park'],
 ['world_clocks','World clock cities','wcs'],
 ['planes.radius_km','Planes within','sel',{15:'15 km',25:'25 km',40:'40 km',60:'60 km'},0,'Around your weather location; from OpenSky Network'],
 ['holidays.show','Holidays','sel',{all:'All holidays',federal:'Federal only',off:'Off'}]]]];
// on System: accounts, the motion sensor's options, the panel, updates
const SYS={acct:[
 ['yahoo.client_id','Yahoo: client ID','txl',0,0,'From your app at developer.yahoo.com/apps'],
 ['yahoo.client_secret','Yahoo: client secret','txl'],
 ['yahoo.redirect_uri','Yahoo: redirect URI','txl',0,0,'Exactly as on your Yahoo app, e.g. https://localhost:8080'],
 ['yahoo.refresh_token','Yahoo: sign-in token','txl',0,0,'Run tools/yahoo_auth.py on your computer; it fills this in'],
 ['yahoo.team_key','Yahoo: team key','txl',0,0,'e.g. 461.l.12345.t.3 (the sign-in script lists your teams)'],
 ['drive_time.tomtom_key','TomTom key (drive time)','txl',0,0,'Free at developer.tomtom.com (2,500 checks a day)'],
 ['update_password','Firmware upload password','txl',0,0,'For Upload a file (user admin). Change it from the default pixelpressbox: anyone on your WiFi could install firmware']],
 motf:[
 ['motion.mount','Where it is mounted','sel',{panel:'On the LED panel',fin:'On the back cover'}],
 ['motion.orientation','Screen direction','sel',{auto:'Automatic',landscape:'Always wide',portrait:'Always tall'}],
 ['motion.taps','Tap the case to change screens','sw'],
 ['motion.tap_force','Tap strength needed','sel',{verylight:'Very light',light:'Light',firm:'Firm (hard knock)'}],['motion.flat_sleep','Screen off when lying flat','sw',0,0,'Only after calibrating'],
 ['motion.mirror','Flip left and right','sw',0,0,'If tall mode shows upside down'],['motion.pitch_invert','Flip lean in games','sw']],
 panf:[
 ['panel.driver','Panel chip','sel',{SHIFTREG:'Standard',FM6126A:'FM6126A',ICN2038S:'ICN2038S',FM6124:'FM6124',MBI5124:'MBI5124'},0,'Change only if the screen is blank or garbled'],
 ['panel.flip','Turn the picture upside down','sw',0,0,'If the LED panel is installed the other way up'],
 ['panel.refresh','Refresh rate','sel',{60:'60 Hz (smoothest dim colours)',90:'90 Hz',120:'120 Hz (smoother motion)',180:'180 Hz'},0,'Takes effect after a restart. Lower it if dim colours look blotchy'],
 ['panel.swap_green_blue','Swap green and blue','sw']],
 updf:[['auto_update.enabled','Update automatically','sw'],['auto_update.hour','Check at','sel',H]]};
// every screen: [settings key, name, the card's key on the clock ('' = several, e.g. one per game), what it is]
const SCR=[
 ['Clocks',[['nixie_clock','Nixie','nixie'],['big_clock','Big digits','bigclock'],['word_clock','Words','wordclock'],['tetris_clock','Tetris','tetris'],['portrait_clock','Tall clock (standing up)',''],['binary_clock','Binary','binary'],['sun_clock','Sun arc','sunarc'],['city_clock','City skyline','city'],['world_clock','World clock','world'],['sand_clock','Sand','sand'],['split_flap_clock','Split-flap','flap'],['dials_clock','Analog + dials','dials'],['terminal_clock','Terminal','terminal'],['slot_clock','Slot machine','slots'],['life_in_weeks','Life in weeks','weeks']]],
 ['Info',[['weather_details','Weather','wx'],['sun_moon','Sun & moon','sunmoon'],['date_progress','Year progress','progress'],['on_this_day','On this day','history'],['word_of_the_day','Word of the day','word'],['dad_jokes','Dad jokes','joke'],['trivia','Trivia','trivia'],['facts_quotes','Facts & quotes','fact'],['billboard','Billboard #1s','billboard'],['national_day','National day','natday'],['hacker_news','Hacker News','hn'],['surf','Surf report','surf'],['iss_map','Space station','iss'],['planets','Planets','planets'],['launches','Rocket launches','launch'],['ride_waits','Ride waits','waits'],['stocks','Stocks',''],['drive_time','Drive time','drive'],['powerball','Powerball','powerball'],['news_alerts','News alerts list','news']]],
 ['Sports',[['win_probability','Win probability',''],['top_performers','Top performers',''],['next_game','Next game',''],['golf','Golf leaderboard','golf'],['fantasy_points','Fantasy points','fpts'],['yahoo_matchup','Yahoo matchup',''],['yahoo_scoreboard','Yahoo league scores',''],['yahoo_standings','Yahoo standings','ystand'],['last_play','Last play',''],['playoff_race','Playoff race',''],['fly_the_w','Win flag','flyw'],['pickem',"Pick'em",'']]],
 ['Fun',[['pet','Pixel pet','pet'],['robot_eyes','Robot eyes','eyes'],['fortune_ball','Fortune ball (shake)','fortune'],['party_tools','Dice, coin & spinner (shake)','party'],['maze','Maze','maze']]],
 ['Ambient',[['fireplace','Fireplace','fire'],['digital_rain','Digital rain','rain'],['aquarium','Aquarium','aquarium'],['bouncing_logo','Bouncing logo','bounce'],['snake','Snake','snake'],['breakout','Breakout','breakout'],['double_pendulum','Pendulum','pendulum'],['newtons_cradle',"Newton's cradle",'cradle'],['water','Water','water'],['images','My pictures','images'],['beer','Beer glass (standing up)',''],['hourglass','Hourglass (standing up)',''],['lava_lamp','Lava lamp (standing up)',''],['game_of_life','Game of Life','life'],['visualizer','Sound visualizer','visualizer'],['noise_meter','Noise meter','noise'],['planes','Planes overhead','planes']]]];
// built-in timing (src/playlist.cpp DEFAULTS); the rest come round normally
const USUAL={fire:'winter evenings',snake:'not in work hours',breakout:'not in work hours',bounce:'not in work hours',eyes:'not in work hours',fortune:'not in work hours',party:'not in work hours',maze:'not in work hours',slots:'not in work hours'};
const WHEN={'':'Usual',often:'More often',evening:'Evenings only',offwork:'Not in work hours',always:'Any time'};
function whenOf(k){const r=(cfg.rotation||{})[k];if(!r)return'';if(r.weight==2)return'often';if(r.from==17)return'evening';if(r.at_work===false)return'offwork';if(r.from===0)return'always';return''}
function setWhen(k,v){const r=Object.assign({},cfg.rotation||{});delete r[k];
 const m={often:{weight:2},evening:{from:17,to:23},offwork:{at_work:false},always:{from:0,to:24,months:[1,2,3,4,5,6,7,8,9,10,11,12],at_work:true}}[v];
 if(m)r[k]=m;set('rotation',r)}
const get=p=>p.split('.').reduce((o,k)=>o==null?o:o[k],cfg);
const put=(p,v)=>{const k=p.split('.'),l=k.pop();let o=cfg;k.forEach(x=>{if(typeof o[x]!='object'||o[x]==null)o[x]={};o=o[x]});o[l]=v};
const set=(p,v)=>{put(p,v);dirty()};
const dirty=()=>{$('sv').dataset.d=1;bar()};
function sw(on,fn,label){const i=E('input',{type:'checkbox',checked:!!on});i.setAttribute('aria-label',label);i.onchange=()=>fn(i.checked);return E('label',{className:'sw'},i,E('i'))}
function row(label,hint,ctl){const s=E('span',{},label);if(hint)s.append(E('small',{},hint));return E('div',{className:'f'},s,ctl)}
function field(d){const[p,label,t,a,b,hint]=d,v=get(p);
 if(t=='sel'){const s=E('select');s.setAttribute('aria-label',label);const o=Object.assign({},a),sv=String(v),ks=Object.keys(a);if(v!=null&&!(sv in o))o[sv]='Custom ('+sv+')';
  const kind=ks.every(k=>k=='true'||k=='false')?0:ks.every(k=>!isNaN(+k))?1:2;
  if(v==null)s.append(E('option',{value:'',textContent:'Default',selected:true}));
  for(const k in o)s.append(E('option',{value:k,textContent:o[k],selected:v!=null&&k==sv}));
  s.onchange=()=>{if(s.value!=='')set(p,kind==0?s.value=='true':kind==1?+s.value:s.value)};return row(label,hint,s)}
 if(t=='sw')return row(label,hint,sw(v,x=>set(p,x),label));
 if(t=='swon')return row(label,hint,sw(v!==false,x=>set(p,x),label));
 if(t=='rng'){const r=E('input',{type:'range',min:a,max:b,value:v==null?a:v});r.setAttribute('aria-label',label);r.oninput=()=>set(p,+r.value);return row(label,hint,r)}
 if(t=='num'){const n=E('input',{type:'number',step:'any',value:v==null?'':v});n.setAttribute('aria-label',label);n.onchange=()=>set(p,+n.value||0);return row(label,hint,n)}
 if(t=='txt'){const n=E('input',{type:'text',value:v||'',maxLength:12});n.setAttribute('aria-label',label);n.onchange=()=>set(p,n.value);return row(label,hint,n)}
 if(t=='lst'){const n=E('input',{type:'text',value:(v||[]).join(', '),autocapitalize:'characters'});n.setAttribute('aria-label',label);n.onchange=()=>set(p,n.value.toUpperCase().split(/[\s,]+/).filter(x=>x));return row(label,hint,n)}
 if(t=='lgs'){let o=v;if(Array.isArray(o)){o={};v.forEach(x=>o[x]=true);put(p,o)}
  const c=E('div',{className:'chips'});for(const k in LG)c.append(chip(LG[k],(o||{})[k],x=>{const n=Object.assign({},get(p));n[k]=x;set(p,n)}));
  const w=E('div',{className:'f',style:'display:block'},E('span',{},label));w.append(c);return w}
 if(t=='chips'){const w=E('div');a.forEach(([name,m])=>{w.append(E('div',{className:'sub'},name));const c=E('div',{className:'chips'});
  for(const k in m)c.append(chip(m[k],get('cards.'+k)!==false,x=>set('cards.'+k,x)));w.append(c)});return w}
 if(t=='cds')return listEd(p,()=>({name:'',date:'',color:'#FFC000'}),(r,i,up)=>[tin(r.name,'Name',x=>up('name',x)),tin(r.date,'2026-12-25 or 12-25',x=>up('date',x)),
  Object.assign(E('input',{type:'color',value:/^#[0-9a-f]{6}$/i.test(r.color||'')?r.color:'#ffc000'}),{onchange(){up('color',this.value.toUpperCase())},title:'Color'})],'Add a countdown','Dates with no year repeat every year.');
 if(t=='fan'){const w=E('div',{className:'f',style:'display:block'},E('span',{},label));w.append(listEd(p,()=>({name:'',league:'nfl',team:''}),(r,i,up)=>{
  const s=E('select');for(const k in LG)s.append(E('option',{value:k,textContent:LG[k],selected:k==r.league}));s.onchange=()=>up('league',s.value);s.setAttribute('aria-label','League');
  const tm=tin(r.team,'Team',x=>up('team',x.toUpperCase()));tm.style.flex='0 0 70px';return[tin(r.name,'Player name',x=>up('name',x)),s,tm]},'Add a player'));return w}
 if(t=='wcs')return listEd(p,()=>({name:'',utc:0,dst:''}),(r,i,up)=>{const n=tin(r.name,'City',x=>up('name',x.toUpperCase()));n.style.flex='1';
  const o=E('input',{type:'number',step:'0.25',value:r.utc==null?0:r.utc});o.setAttribute('aria-label','Hours from UTC');o.style.flex='0 0 74px';o.title='Hours from UTC';o.onchange=()=>up('utc',+o.value||0);
  const d=E('select');d.setAttribute('aria-label','Daylight saving');for(const[k,v]of[['','No DST'],['us','US DST'],['eu','EU DST'],['au','AU DST']])d.append(E('option',{value:k,textContent:v,selected:(r.dst||'')==k}));d.style.minWidth='0';d.onchange=()=>up('dst',d.value);return[n,o,d]},'Add a city','Hours from UTC in standard time, e.g. -5 for New York, 5.5 for Mumbai. Up to 4 show.');
 if(t=='fpts')return fptsEd(p);
 if(t=='date'){const n=E('input',{type:'date',value:v||''});n.setAttribute('aria-label',label);n.onchange=()=>set(p,n.value);return row(label,hint,n)}
 if(t=='txl'){const n=E('input',{type:'text',value:v||'',maxLength:400});n.setAttribute('aria-label',label);n.style.minWidth='0';
  n.onchange=()=>{set(p,n.value.trim());if(p=='drive_time.address'){put('drive_time.lat',0);put('drive_time.lon',0)}if(p=='drive_time.from_address'){put('drive_time.from_lat',0);put('drive_time.from_lon',0)}};
  const w=E('div',{className:'f',style:'display:block'},E('span',{},label));if(hint)w.firstChild.append(E('small',{},hint));n.style.width='100%';w.append(n);return w}
 if(t=='kws'){const n=E('input',{type:'text',value:(v||['trade','traded','injury','injured','out for','torn','signs','released']).join(', ')});n.setAttribute('aria-label',label);
  n.onchange=()=>set(p,n.value.toLowerCase().split(',').map(x=>x.trim()).filter(x=>x));return row(label,hint,n)}
 if(t=='park'){const s=E('select');s.setAttribute('aria-label',label);const P={16:'Disneyland',17:'California Adventure',66:'Universal Studios Hollywood',61:"Knott's Berry Farm",32:'Six Flags Magic Mountain',279:'Legoland California',6:'Magic Kingdom',5:'EPCOT',7:'Hollywood Studios',8:'Animal Kingdom',65:'Universal Orlando',64:'Islands of Adventure'};
  const cur=String(v||16);for(const k in P)s.append(E('option',{value:k,textContent:P[k],selected:k==cur}));
  s.onchange=()=>{set(p,s.value);set('ride_waits.park_name',P[s.value].toUpperCase().replace("'",'').slice(0,12))};return row(label,'From queue-times.com',s)}
 if(t=='stk')return stkEd(p);
 if(t=='pick')return pickEd(p);
 return E('div')}
// ---- fantasy football: players to track (searched on ESPN from the phone), team names, week and the league's scoring
const FDEF={passYds:.04,passTD:5,passInt:-2,rushYds:.1,rushTD:6,recYds:.1,recTD:6,rec:.5,fumLost:-2,fgMade:3,xpMade:1,fgMiss:-2,xpMiss:-1,
 kickRetTD:6,puntRetTD:6,defTD:6,sack:1,intDef:1,fumRecovered:1,tackleSolo:0,tackleTotal:0,passDefended:0,
 dstSack:1,dstInt:2,dstFumRec:2,dstTD:6,dstSafety:2,dstRetTD:0,pass400:2,rush150:2,rec150:2};
const FLBL={passYds:'Passing yard',passTD:'Passing TD',passInt:'Interception thrown',rushYds:'Rushing yard',rushTD:'Rushing TD',recYds:'Receiving yard',recTD:'Receiving TD',
 rec:'Reception',fumLost:'Fumble lost',fgMade:'Field goal',xpMade:'Extra point',fgMiss:'Missed FG',xpMiss:'Missed XP',kickRetTD:'Kick return TD',puntRetTD:'Punt return TD',
 defTD:'Defensive TD (player)',sack:'Sack (player)',intDef:'Interception (player)',fumRecovered:'Fumble recovery (player)',tackleSolo:'Solo tackle',tackleTotal:'Tackle',passDefended:'Pass defended',
 dstSack:'D/ST sack',dstInt:'D/ST interception',dstFumRec:'D/ST fumble recovery',dstTD:'D/ST touchdown',dstSafety:'D/ST safety',dstRetTD:'D/ST return TD',
 pass400:'Bonus: 400 passing yards',rush150:'Bonus: 150 rushing yards',rec150:'Bonus: 150 receiving yards'};
const FPA=[[0,10],[6,7],[13,4],[20,1],[27,0],[34,-1],[999,-4]];
const NFL='ARI Cardinals Arizona|ATL Falcons Atlanta|BAL Ravens Baltimore|BUF Bills Buffalo|CAR Panthers Carolina|CHI Bears Chicago|CIN Bengals Cincinnati|CLE Browns Cleveland|DAL Cowboys Dallas|DEN Broncos Denver|DET Lions Detroit|GB Packers GreenBay|HOU Texans Houston|IND Colts Indianapolis|JAX Jaguars Jacksonville|KC Chiefs KansasCity|LV Raiders LasVegas|LAC Chargers|LAR Rams|MIA Dolphins Miami|MIN Vikings Minnesota|NE Patriots NewEngland|NO Saints NewOrleans|NYG Giants|NYJ Jets|PHI Eagles Philadelphia|PIT Steelers Pittsburgh|SF 49ers SanFrancisco|SEA Seahawks Seattle|TB Buccaneers TampaBay|TEN Titans Tennessee|WSH Commanders Washington'.split('|').map(x=>x.split(' '));
const fnorm=s=>String(s||'').toLowerCase().normalize('NFD').replace(/[̀-ͯ]/g,'').replace(/\b(jr|sr|ii|iii|iv|v)\b/g,'').replace(/[^a-z0-9]/g,'');
const isDst=p=>/^(DEF|DST|D\/ST|D)$/i.test(String(p||'').trim());
function dstTeam(name,team){const k=[fnorm(team),fnorm(name)];return NFL.find(t=>t.some(w=>k.includes(fnorm(w))))}
function fsearch(q){return fetch('https://site.web.api.espn.com/apis/common/v3/search?type=player&sport=football&league=nfl&limit=10&query='+encodeURIComponent(q))
 .then(r=>r.json()).then(d=>(d.items||[]).filter(i=>i.league=='nfl'&&i.isActive!==false).map(i=>({id:String(i.id),name:i.displayName,pos:(i.position&&i.position.abbreviation)||'',
 team:((i.teamRelationships||[])[0]||{}).core?((i.teamRelationships[0].core.abbreviation)||''):''})))}
function fptsEd(p,prevLog){const w=E('div');const fp=()=>{const o=get(p);return o&&typeof o=='object'?o:{}};
 const upd=(k,v)=>{const o=Object.assign({},fp());o[k]=v;set(p,o)};const players=()=>Array.isArray(fp().players)?fp().players:[];
 const msg=E('p',{className:'mut'});
 const add=(pl,side)=>{if(players().some(x=>x.side==side&&(x.id?x.id==pl.id:x.pos=='DST'&&x.team==pl.team)))return msg.textContent=pl.name+' is already on that team.';
  upd('players',players().concat([Object.assign({},pl,{side})]));list();msg.textContent='Added '+pl.name+'.'};
 // names, week
 w.append(row('My team','',tin(fp().me||'','My team',x=>upd('me',x))),row('Opponent','',tin(fp().opp||'','Opponent',x=>upd('opp',x))));
 const wk=E('select');wk.setAttribute('aria-label','Week');wk.append(E('option',{value:0,textContent:'This week'}));for(let i=1;i<=18;i++)wk.append(E('option',{value:i,textContent:'Week '+i}));
 wk.value=fp().week||0;wk.onchange=()=>upd('week',+wk.value);w.append(row('Week','The clock follows ESPN\'s current week unless you pick one',wk));
 // search
 w.append(E('div',{className:'sub'},'Add players'));
 const q=E('input',{type:'text',placeholder:'Player name',autocapitalize:'words'});q.setAttribute('aria-label','Player name');q.style.flex='1';
 const res=E('div');const go2=()=>{const v=q.value.trim();if(!v)return;res.textContent='Searching...';fsearch(v).then(l=>{res.textContent='';if(!l.length)res.textContent='No NFL player by that name.';
  l.forEach(pl=>res.append(E('div',{className:'rowl'},E('span',{style:'flex:1'},pl.name+' ',E('small',{className:'mut'},pl.pos+' '+pl.team)),
   E('button',{textContent:'+ Mine',onclick:()=>add(pl,'me')}),E('button',{textContent:'+ Theirs',onclick:()=>add(pl,'opp')}))))}).catch(()=>res.textContent='ESPN search did not answer. Check the phone\'s internet.')};
 const sb=E('button',{textContent:'Search',onclick:go2});q.onkeydown=e=>{if(e.key=='Enter'){e.preventDefault();go2()}};
 w.append(E('div',{className:'rowl'},q,sb),res);
 const ds=E('select');ds.setAttribute('aria-label','Team defence');NFL.forEach(t=>ds.append(E('option',{value:t[0],textContent:t[0]+' '+t[1]})));
 const dpl=()=>{const t=NFL.find(x=>x[0]==ds.value);return{id:'',name:t[0]+' D/ST',pos:'DST',team:t[0]}};
 w.append(E('div',{className:'rowl'},E('span',{style:'flex:1'},'Team defence'),ds,E('button',{textContent:'+ Mine',onclick:()=>add(dpl(),'me')}),E('button',{textContent:'+ Theirs',onclick:()=>add(dpl(),'opp')})));
 // import
 const ta=E('textarea',{placeholder:'[me] My Team\nJosh Allen, QB, BUF\nLions, DEF, DET\n\n[opp] Their Team\nTravis Kelce, TE, KC',rows:6});ta.setAttribute('aria-label','Roster to import');
 const log=E('pre',{className:'mut',style:'white-space:pre-wrap;font-size:12.5px;margin:6px 0'},prevLog||'');
 const imp=E('button',{textContent:'Import roster',onclick:async()=>{imp.disabled=true;log.textContent='';let side='me',out=[],bad=0;const o=Object.assign({},fp());
  for(const raw of ta.value.split('\n')){const line=raw.trim();if(!line||line[0]=='#')continue;const sec=line.match(/^\[(me|opp)\]\s*(.*)$/i);
   if(sec){side=sec[1].toLowerCase();if(sec[2])o[side=='me'?'me':'opp']=sec[2].trim();continue}
   const[name,pos,team]=line.split(',').map(x=>(x||'').trim());if(!name)continue;
   if(isDst(pos)){const t=dstTeam(name,team);if(t){out.push({id:'',name:t[0]+' D/ST',pos:'DST',team:t[0],side});log.textContent+='ok     '+name+' -> '+t[0]+' D/ST\n'}else{bad++;log.textContent+='MISS   '+name+' (no NFL team by that name)\n'}continue}
   let hits=[];try{hits=await fsearch(name)}catch(e){}
   if(team)hits=hits.filter(h=>h.team.toUpperCase()==team.toUpperCase());
   if(pos&&hits.length>1)hits=hits.filter(h=>h.pos.toUpperCase()==pos.toUpperCase()||(pos.toUpperCase()=='K'&&h.pos=='PK'));
   if(hits.length>1){const ex=hits.filter(h=>fnorm(h.name)==fnorm(name));if(ex.length)hits=ex}
   if(hits.length==1){out.push(Object.assign({},hits[0],{side}));log.textContent+='ok     '+name+' -> '+hits[0].name+' ('+hits[0].pos+' '+hits[0].team+')\n'}
   else{bad++;log.textContent+=(hits.length?'AMBIG  ':'MISS   ')+name+(hits.length?' -> '+hits.map(h=>h.pos+' '+h.team).join(', '):'')+'\n'}}
  o.players=out;set(p,o);w.replaceWith(fptsEd(p,log.textContent+(bad?'\n'+bad+' need help: add a position and team, e.g. James Cook, RB, BUF, then import again.':'\nEvery name found. Save to send it to the clock.')));
  }});
 w.append(E('div',{className:'sub'},'Or paste a whole roster'),E('p',{className:'mut'},'One player per line: name, then position and team if the name is common. Sections [me] and [opp]. OctoBoxVR\'s roster.txt works as is. Importing replaces the lists below.'),ta,imp,log);
 // the lists
 const lists=E('div');w.append(lists,msg);
 function list(){lists.textContent='';const l=players();for(const side of['me','opp']){lists.append(E('div',{className:'sub'},side=='me'?(fp().me||'My team'):(fp().opp||'Opponent')));
  const mine=l.map((x,i)=>[x,i]).filter(([x])=>(x.side||'me')==side);if(!mine.length)lists.append(E('p',{className:'mut'},'Nobody yet.'));
  mine.forEach(([x,i])=>{const sw2=E('button',{textContent:'⇄',title:'Move to the other team',onclick:()=>{const n=l.slice();n[i]=Object.assign({},x,{side:side=='me'?'opp':'me'});upd('players',n);list()}});
   const del=E('button',{textContent:'×',title:'Remove',onclick:()=>{const n=l.slice();n.splice(i,1);upd('players',n);list()}});sw2.setAttribute('aria-label','Move');del.setAttribute('aria-label','Remove');
   lists.append(E('div',{className:'rowl'},E('span',{style:'flex:1'},x.name+' ',E('small',{className:'mut'},x.pos+' '+x.team)),sw2,del))})}}
 list();
 // scoring
 const sc=E('details',{},E('summary',{},'Scoring rules'));const sd=E('div');sc.append(sd);
 const rules=()=>Object.assign({},FDEF,fp().scoring||{});
 const draw=()=>{sd.textContent='';const r=rules();for(const k in FLBL){const n=E('input',{type:'number',step:'any',value:r[k]});n.setAttribute('aria-label',FLBL[k]);n.style.width='90px';
   n.onchange=()=>{const o=Object.assign({},rules());o[k]=+n.value||0;upd('scoring',o)};sd.append(row(FLBL[k],'',n))}
  const pa=E('input',{type:'text',value:(fp().dst_points_allowed||FPA).map(t=>t[0]+':'+t[1]).join(', ')});pa.setAttribute('aria-label','D/ST points allowed');pa.style.width='100%';
  pa.onchange=()=>{const t=pa.value.split(',').map(x=>x.split(':').map(Number)).filter(x=>x.length==2&&!x.some(isNaN));if(t.length)upd('dst_points_allowed',t)};
  sd.append(E('div',{className:'f',style:'display:block'},E('span',{},'D/ST points allowed',E('small',{},'max points allowed : fantasy points, first match wins')),pa));
  sd.append(E('button',{textContent:'Reset to my league\'s rules',style:'margin:8px 0',onclick:()=>{const o=Object.assign({},fp());o.scoring=Object.assign({},FDEF);o.dst_points_allowed=FPA;set(p,o);draw()}}))};
 draw();w.append(sc);
 w.append(E('p',{className:'mut'},'Points use ESPN\'s live box scores. Field goals score a flat amount (ESPN does not give each kick\'s distance) and 2-point conversions are not counted.'));
 return w}
// ---- stocks: symbols from Robinhood's stock-token list (fetched through the clock)
let STL=null;
function stkEd(p){const w=E('div');const l=()=>Array.isArray(get(p))?get(p):['SPY','QQQ','AAPL'];
 const draw=()=>{w.textContent='';const c=E('div',{className:'chips'});
  l().forEach((sym,i)=>{const x=E('button',{textContent:sym+'  ×',title:'Remove'});x.onclick=()=>{const n=l().slice();n.splice(i,1);set(p,n);draw()};c.append(x)});
  w.append(c);const dl=E('datalist',{id:'stl'});(STL||[]).forEach(([s,n])=>dl.append(E('option',{value:s,label:n})));
  const inp=E('input',{type:'text',placeholder:'Symbol, e.g. NVDA',autocapitalize:'characters'});inp.setAttribute('list','stl');inp.setAttribute('aria-label','Add a stock');
  const msg=E('p',{className:'mut'},STL?STL.length+' stocks and funds available.':'Load the list to check symbols as you type.');
  const add=E('button',{textContent:'Add'});add.onclick=()=>{const v=inp.value.trim().toUpperCase();if(!v)return;
   if(STL&&!STL.some(([s])=>s==v)){msg.textContent=v+' is not on Robinhood\'s list.';return}
   if(l().includes(v)||l().length>=12){msg.textContent=l().length>=12?'Up to 12 stocks.':v+' is already in.';return}set(p,l().concat([v]));draw()};
  const ld=E('button',{textContent:STL?'Reload list':'Load the list'});ld.onclick=()=>{ld.disabled=true;msg.textContent='Asking the clock...';
   fetch('/stocks/list').then(r=>r.json()).then(x=>{STL=x;draw()}).catch(()=>{msg.textContent='Could not load the list.';ld.disabled=false})};
  w.append(E('div',{className:'rowl'},inp,add,ld),dl,msg,E('p',{className:'mut'},'Prices from Robinhood stock tokens, every 2 minutes on weekdays.'))};
 draw();return w}
// ---- pick'em: tap the team you think wins each game on the clock's scoreboard
function pickEd(p){const w=E('div');const picks=()=>Array.isArray(get(p))?get(p):[];
 const msg=E('p',{className:'mut'},'Loading games from the clock...');w.append(msg);
 fetch('/pickem/games').then(r=>r.json()).then(gs=>{const draw=()=>{w.textContent='';
  if(!gs.length){w.append(E('p',{className:'mut'},'No games on the clock right now. Turn on a league under Sports.'));return}
  const by={};gs.forEach(g=>(by[g.lg]=by[g.lg]||[]).push(g));
  for(const lg in by){w.append(E('div',{className:'sub'},(LG[lg]||lg.toUpperCase())));
   by[lg].sort((a,b)=>a.t-b.t).forEach(g=>{const cur=picks().find(x=>x.league==lg&&x.game==g.id);const started=g.s!='p';
    const b=team=>{const on=cur&&cur.pick==team;const x=E('button',{textContent:team,className:on?'p':''});x.disabled=started;
     x.onclick=()=>{const n=picks().filter(q=>!(q.league==lg&&q.game==g.id));if(!on)n.push({league:lg,game:g.id,pick:team});set(p,n);draw()};return x};
    const when=new Date(g.t*1000).toLocaleString([], {weekday:'short',hour:'numeric',minute:'2-digit'});
    w.append(E('div',{className:'rowl'},b(g.a),E('span',{className:'mut',style:'flex:1;text-align:center'},'@ '+when+(g.ln?' · '+g.ln:'')),b(g.h)))})}
  const clr=E('button',{textContent:'Clear finished picks'});clr.style.marginTop='8px';
  clr.onclick=()=>{const live=new Set(gs.filter(g=>g.s=='p'||g.s=='i').map(g=>g.lg+':'+g.id));set(p,picks().filter(x=>live.has(x.league+':'+x.game)));draw()};
  w.append(clr,E('p',{className:'mut'},'Picks lock when a game starts. Your season record is kept on the clock.'))};draw()})
 .catch(()=>{msg.textContent='Could not reach the clock.'});return w}
function tin(v,ph,fn){const i=E('input',{type:'text',value:v||'',placeholder:ph});i.setAttribute('aria-label',ph);i.onchange=()=>fn(i.value);return i}
function chip(label,on,fn){const i=E('input',{type:'checkbox',checked:!!on});i.onchange=()=>fn(i.checked);return E('label',{className:'chip'},i,E('span',{},label))}
function listEd(p,blank,cells,addText,note){const w=E('div');const draw=()=>{w.textContent='';const l=Array.isArray(get(p))?get(p):[];
 l.forEach((r,i)=>{const x=E('button',{textContent:'×',title:'Remove'});x.setAttribute('aria-label','Remove');x.onclick=()=>{const n=l.slice();n.splice(i,1);set(p,n);draw()};
  w.append(E('div',{className:'rowl'},...cells(r,i,(k,v)=>{const n=l.slice();n[i]=Object.assign({},r,{[k]:v});set(p,n);r=n[i]}),x))});
 const a=E('button',{textContent:addText});a.style.margin='6px 0 10px';a.onclick=()=>{set(p,l.concat([blank()]));draw()};w.append(a);if(note)w.append(E('p',{className:'mut'},note))};draw();return w}

// ---- settings: grouped, collapsible, searchable
function build(){const f=$('form');f.textContent='';S.forEach(([name,fs],n)=>{const d=E('details',{className:'card',open:n==0},E('summary',{},name)),i=E('div',{className:'in'});
 fs.forEach(x=>{let el=field(x);if(['fpts','pick','stk','cds'].includes(x[2]))el=E('div',{},E('div',{className:'sub'},x[1]),el);
  el.dataset.q=(name+' '+x[1]+' '+(x[5]||'')).toLowerCase();i.append(el)});d.append(i);f.append(d)});
 for(const id in SYS){const c=$(id);c.textContent='';SYS[id].forEach(x=>c.append(field(x)))}
 $('raw').value=JSON.stringify(cfg,null,1);screens();find()}
function find(){const q=$('fq').value.trim().toLowerCase();document.querySelectorAll('#form details').forEach((d,n)=>{let any=0;
 d.querySelectorAll('.in>*').forEach(el=>{const hit=!q||(el.dataset.q||'').includes(q)||(el.textContent||'').toLowerCase().includes(q);el.classList.toggle('hide',!hit);any|=hit});
 d.classList.toggle('hide',!any);if(q)d.open=any;else d.open=n==0})}
$('fq').oninput=find;
// ---- screens: on/off, when, show now
let onClock=[];
function screens(){const w=$('scr');if(!cfg)return;w.textContent='';const q=$('sq').value.trim().toLowerCase();
 SCR.forEach(([grp,list])=>{const rows=list.filter(([k,n])=>!q||n.toLowerCase().includes(q)||grp.toLowerCase().includes(q));if(!rows.length)return;
  w.append(E('div',{className:'lbl'},grp));
  rows.forEach(([k,n,ck])=>{const on=get('cards.'+k)!==false,sp=E('span',{},n);
   if(ck&&USUAL[ck])sp.append(E('small',{},'Usually '+USUAL[ck]));
   const r=E('div',{className:'sr'},sp);
   if(ck&&on&&(grp=='Ambient'||grp=='Fun'||grp=='Clocks')){const s=E('select');s.setAttribute('aria-label','When '+n+' comes round');
    for(const v in WHEN)s.append(E('option',{value:v,textContent:WHEN[v],selected:whenOf(ck)==v}));s.onchange=()=>setWhen(ck,s.value);r.append(s)}
   if(ck&&onClock.includes(ck)){const b=E('button',{className:'s',textContent:'Show'});b.onclick=()=>{go('/jump?k='+encodeURIComponent(ck));toast(n+' on the clock now')};r.append(b)}
   r.append(sw(on,x=>{set('cards.'+k,x);screens()},n));w.append(r)})});
 if(!w.childNodes.length)w.append(E('p',{className:'mut'},'No screen called that.'))}
$('sq').oninput=screens;
// ---- save: live when only screens / night / clock changed, else the clock restarts
function bar(){$('bar').style.display=tab>0&&$('sv').dataset.d?'block':'none'}
function toast(t){$('st').textContent=t;clearTimeout(toast.t);toast.t=setTimeout(status,4000)}
function save(text){$('sv').disabled=$('rs').disabled=true;return fetch('/save',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'cfg='+encodeURIComponent(text)})
 .then(r=>r.ok?r.text():Promise.reject()).then(t=>{delete $('sv').dataset.d;bar();$('sv').disabled=$('rs').disabled=false;
  if(t=='applied'){toast('Saved. The clock has it now.');try{cfg=JSON.parse(text)}catch(e){};$('raw').value=JSON.stringify(cfg,null,1)}
  else{toast('Saved. The clock is restarting...');setTimeout(()=>location.reload(),9000)}})
 .catch(()=>{alert('Not saved. Check the settings and try again.');$('sv').disabled=$('rs').disabled=false})}
$('sv').onclick=()=>save(JSON.stringify(cfg,null,1));
$('rs').onclick=()=>{try{JSON.parse($('raw').value)}catch(e){alert('That file has a mistake in it: '+e.message);return}save($('raw').value)};
function loadCfg(){return fetch('/config').then(r=>r.json()).then(c=>{cfg=c;build()}).catch(()=>{$('form').innerHTML='<div class="card mut">The settings file on the card could not be read. Fix it under System, Edit the settings file.</div>';fetch('/config').then(r=>r.text()).then(t=>$('raw').value=t)})}
const go=u=>fetch(u).then(()=>setTimeout(status,600));
document.addEventListener('click',e=>{const b=e.target.closest('[data-go]');if(!b)return;
 if(b.dataset.go=='/restart'&&!confirm('Restart the clock?'))return;go(b.dataset.go).then(()=>{if(b.dataset.go.startsWith('/todo'))todo()})});
document.querySelectorAll('nav button').forEach((b,i)=>b.onclick=()=>{tab=i;document.querySelectorAll('nav button').forEach((x,j)=>x.classList.toggle('on',i==j));
 document.querySelectorAll('section').forEach((x,j)=>x.classList.toggle('on',i==j));bar();scrollTo(0,0);if(i==0)todo();if(i==3){wifi();mot()}});
// ---- the live panel: the clock's last frame, a few times a second while this tab is open
const cv=$('cv'),cx=cv.getContext('2d');let frameBusy=0,lastNo='';
function frame(){if(tab!=0||document.hidden||frameBusy)return;frameBusy=1;
 fetch('/frame').then(r=>{if(!r.ok)throw 0;const sz=(r.headers.get('X-Size')||'64x32').split('x').map(Number),no=r.headers.get('X-Frame');return r.arrayBuffer().then(b=>[b,sz,no])})
 .then(([b,[w,h],no])=>{frameBusy=0;if(no&&no==lastNo)return;lastNo=no;const px=new Uint16Array(b),P=6;
  if(cv.width!=w*P||cv.height!=h*P){cv.width=w*P;cv.height=h*P;cv.classList.toggle('tall',h>w)}
  cx.fillStyle='#050608';cx.fillRect(0,0,cv.width,cv.height);
  for(let i=0;i<w*h&&i<px.length;i++){const c=px[i],x=i%w,y=(i/w)|0;const r=(c>>11)*255/31|0,g=((c>>5)&63)*255/63|0,bl=(c&31)*255/31|0;
   cx.fillStyle=c?'rgb('+r+','+g+','+bl+')':'#15171c';cx.beginPath();cx.arc(x*P+P/2,y*P+P/2,P*.42,0,7);cx.fill()}})
 .catch(()=>{frameBusy=0;$('cvh').textContent='The picture of the panel is not available.'})}
setInterval(frame,300);
let hold=0,held=0;const pv=$('pv');
pv.addEventListener('pointerdown',()=>{held=0;hold=setTimeout(()=>{held=1;go('/pin?k=__current__');toast('Keeping this screen on.')},600)});
pv.addEventListener('pointerup',()=>{clearTimeout(hold);if(!held)go('/next').then(()=>setTimeout(frame,400))});
pv.addEventListener('pointerleave',()=>{clearTimeout(hold);held=1});pv.addEventListener('pointercancel',()=>{clearTimeout(hold);held=1});pv.addEventListener('contextmenu',e=>e.preventDefault());
['Dodger','TiltyBird','MarbleRun','Catch','Breakout','Racer','Balance','Pong','Simon','Lander','Reaction','Blockfall (stand it up)'].forEach((g,i)=>$('games').append(E('button',{textContent:g,onclick:()=>go('/game?g='+i)})));
let sandS=60;const sandShow=()=>{$('sv5').textContent=Math.floor(sandS/60)+':'+String(sandS%60).padStart(2,'0')};
$('sm').onclick=()=>{sandS=Math.max(15,sandS-15);sandShow()};$('sp').onclick=()=>{sandS=Math.min(5940,sandS+15);sandShow()};$('ss').onclick=()=>go('/sand?s='+sandS);sandShow();
function todo(){fetch('/todo').then(r=>r.json()).then(l=>{const u=$('tl');u.textContent='';l.forEach((x,i)=>{
 if(x.source==='microsoft'){u.append(E('li',{},E('span',{},'MS To Do · '+x.t)));return}
 const c=E('input',{type:'checkbox',checked:!!x.d});c.setAttribute('aria-label','Done');c.onchange=()=>fetch('/todo/done?i='+i).then(todo);
 const b=E('button',{textContent:'×'});b.setAttribute('aria-label','Delete');b.onclick=()=>fetch('/todo/del?i='+i).then(todo);u.append(E('li',{className:x.d?'d':''},c,E('span',{},x.t),b))});
 if(!l.length)u.append(E('li',{className:'mut'},'Nothing yet'))})}
$('tf').onsubmit=e=>{e.preventDefault();const v=$('nt').value.trim();if(v)fetch('/todo/add?t='+encodeURIComponent(v)).then(()=>{$('nt').value='';todo()})};
function status(){fetch('/status').then(r=>r.json()).then(s=>{$('st').textContent=s.line||'Connected';$('ms').textContent=s.ms||'';if(!upd)$('fw').textContent='Version '+s.fw+(s.boot?' | Running '+(s.up_min<120?s.up_min+' min':Math.floor(s.up_min/60)+' h')+', last start: '+s.boot:'')}).catch(()=>{$('st').textContent='Clock not reachable'});
 fetch('/cards').then(r=>r.json()).then(c=>{const keys=c.cards.map(x=>x.k);if(keys.join()!=onClock.join()){onClock=keys;if(tab==1&&document.activeElement.tagName!='SELECT')screens()}
  const pc=c.cards.find(x=>x.k==c.pinned);$('pn').style.display=c.pinned?'':'none';$('pnt').textContent=c.pinned?'Staying on '+(pc?pc.l:c.pinned):'';
  $('keep').classList.toggle('on',!!c.pinned)}).catch(()=>{});drv()}
function drv(){fetch('/drive').then(r=>r.json()).then(d=>{const v=$('dv'),to=(d.label||'drive').toLowerCase(),on=d.ok||(cfg&&get('drive_time.address'));$('dc').classList.toggle('hide',!on);
 if(d.ok){const m=Math.round((Date.now()/1e3-d.at)/60);v.className='';v.textContent=d.minutes+' min to '+to+(d.delay>0?' (+'+d.delay+' traffic)':', clear roads')+' · '+d.miles+' mi · '+(m<1?'just now':m+' min ago')}
 else{v.className='mut';v.textContent=d.status||'No drive time yet.'}}).catch(()=>{})}
$('dr').onclick=()=>{$('dv').textContent='Asking TomTom...';fetch('/drive?refresh=1').then(()=>setTimeout(drv,5000))};
function wifi(){fetch('/wifi').then(r=>r.json()).then(w=>{$('wc').textContent=w.current?'Connected to '+w.current:'Not connected';const u=$('wl');u.textContent='';
 w.saved.forEach(s=>{const b=E('button',{textContent:'Forget'});b.onclick=()=>{if(confirm('Forget '+s+'?'))fetch('/wifi/del?s='+encodeURIComponent(s)).then(wifi)};
  u.append(E('li',{},E('span',{},s+(s==w.current?' (in use)':'')),b))})}).catch(()=>{})}
const OR=['Upright, wide','Standing on its left edge','Upside down','Standing on its right edge'],f2=a=>a.map(v=>(v<0?'':'+')+v.toFixed(2)).join('  ');
function mot(){if(tab!=3)return;fetch('/motion').then(r=>r.json()).then(m=>{if(!m.present){$('mo').textContent='No motion sensor found. Check the four wires, then restart the clock.';$('mv').style.display='none';return}
 $('mv').style.display='';if(!mot.msg)$('mo').textContent=m.cal?'Calibrated.':'Not calibrated: using the "'+(m.mount=='fin'?'on the back cover':'on the LED panel')+'" setting.';
 $('m1').textContent=m.flat?'Lying flat':OR[m.orient];$('m2').textContent=f2(m.g);$('m3').textContent=f2(m.raw)}).catch(()=>{})}
document.addEventListener('click',e=>{const b=e.target.closest('[data-cal]');if(b)fetch('/motion/cal?s='+b.dataset.cal).then(r=>r.text()).then(t=>{mot.msg=1;$('mo').textContent=t;setTimeout(()=>mot.msg=0,8000)})});
setInterval(mot,500);
$('wf').onsubmit=e=>{e.preventDefault();const s=$('ws').value.trim();if(!s)return;fetch('/wifi/add',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},
 body:'s='+encodeURIComponent(s)+'&p='+encodeURIComponent($('wp').value)}).then(r=>{if(!r.ok)alert('Could not save that network.');$('ws').value=$('wp').value='';wifi()})};
let upd=0;$('cu').onclick=()=>{const b=$('cu'),f=$('fw');upd=1;b.disabled=true;f.textContent='Asking for a newer version...';let n=0;fetch('/checkupdate').catch(()=>{});
 const t=setInterval(()=>{n++;const done=()=>{clearInterval(t);b.disabled=false;upd=0};fetch('/status').then(r=>r.json()).then(s=>{f.textContent='Version '+s.fw+(s.ota?' ('+Math.round(s.ota/1024)+' KB)':'');
  if(/Up to date|failed|off/.test(s.fw))done()}).catch(()=>{if(n>3)f.textContent='Restarting with the new version. Reload in a moment.'});if(n>150)done()},2000)};
fetch('/sounds').then(r=>r.json()).then(l=>{if(!l.length)return;const s=$('snd');s.textContent='';l.forEach(n=>s.append(E('button',{textContent:n,onclick:()=>fetch('/test?s='+encodeURIComponent(n))})))}).catch(()=>{});
addEventListener('beforeunload',e=>{if($('sv').dataset.d)e.preventDefault()});
document.addEventListener('visibilitychange',frame);
loadCfg().then(()=>{const t=['#home','#screens','#settings','#system'].indexOf(location.hash);if(t>0)document.querySelectorAll('nav button')[t].click()});
todo();status();wifi();setInterval(status,5000);frame();
</script></body></html>)HTML";
