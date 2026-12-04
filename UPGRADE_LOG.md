## Nixie tubes and built-in game sounds (2026-11-30)
- Nixie: four equal tubes with faint white outlines, light grey glass and bright orange digits;
  leading zero before 10 (09:42), with two orange colon dots between the middle tubes.
- Firmware-generated game effects: menu tick/start, game-over crash, custom win clip for a new best
  with a synthesized fanfare fallback, plus game-specific feedback (pipes, catches, bounces, goals,
  Simon notes, Lander engine, Reaction cues and BLOCKFALL moves/lines). No new SD-card files needed.
- Custom high-score win clips also respect the Game sounds switch (release review fix).
- Settings > Sound > Game sounds (`sound.games`), on by default. Player-triggered sounds work during
  quiet hours; the no-sensor autopilot demo stays silent.
- Verified: `bash tools/desktop_build.sh all` passed every desktop test suite and all day/night
  simulators (252 night frames); BLOCKFALL autopilot survived 10 minutes.
- LED audit: Nixie passed day/night; one unrelated heart-eyes frame flagged for glare; no night frames flagged.
- Release built with `tools/release.sh`: 2026.11.30-1423, OTA image 2,321,392 bytes,
  MD5 `3c893237b34e37580c090d04468cf268`. Physical display and speaker review pending installation.

## M11 - games: colour, controls, triple tap (2026-11-29)
- BLOCKFALL sideways: a light tilt moves exactly one column; only a hard tilt (past 0.55) keeps sliding, after a
  0.33 s pause, at 4-8 frames a step. Start/stop thresholds 0.30/0.15 so sensor noise near the edge no longer
  re-triggers steps. Desktop check, 1 s of a light lean: old 3-4 columns, new 1.
- Three quick taps (inside 0.65 s) in any game return to the games menu.
- Simon: the cursor no longer flickers between the middle pads when the clock is level (hysteresis).
- Breakout: bricks are hit where they're drawn (the ball bounced off the empty row under each brick).
- Colour: Dodger dusk sky and rushing meadow, red wingtips; TiltyBird deep sky (the bright full-panel blue drowned
  everything), clouds, shaded pipes, striped grass; MarbleRun gradient walls (new colours each maze), shiny marble,
  breathing hole; Catch apples/oranges/plums/limes, a visible bomb with a warning light, woven basket; Breakout
  bevelled bricks recoloured per level, blue paddle; Racer deeper grass; Pong visible net, score and shaded
  paddles; Simon unlit pads at 32% (18% vanished on the LEDs); Lander moon-rock ground, twinkling stars, gold lander
  with a flame; BLOCKFALL brighter walls, hollow ghost piece; menu tinted per game with arrows and position dots.
- Checked: all desktop tests and the games autopilot sim pass (BLOCKFALL autopilot still 10 min), firmware builds.


## M10 - drive time you can find, keys kept on the clock (2026-11-29)
- Drive time: new Starting point setting (blank = the Weather lat/lon, as before). Addresses are looked up near
  the clock, so "100 Main St" without a city finds the local one. Missing key, address not found, key
  rejected, limit used up and no route each leave a plain reason; the card used to just never appear.
- Phone page, Remote tab: a Drive time card (minutes, traffic, miles, how old) with Show on clock and Check now
  (at most once a minute). New routes `/drive` (JSON, `?refresh=1`) and `/jump?k=` (show one card without
  pinning it). A pinned screen is now spelled out under the picker ("The clock is staying on Game of Life...").
- Security: `/config` no longer sends the Yahoo/Spotify secrets and tokens, the TomTom key or the upload password
  to whoever opens the page; it sends "(saved on the clock)" and `/save` puts the stored value back.
  `tools/yahoo_auth.py` still works (it merges). Logged request URLs drop the query string (the TomTom key was in it).
  Upload password is now on the phone page; an empty one falls back to the default instead of opening /update.
- Released as 2026.11.29-0227 (GitHub main) and installed on the clock over WiFi. Starting point set to the office;
  the clock reports 10 min / 5.6 mi to HOME. Secrets confirmed masked on the live /config.
- tools/make_images.py: phone photos (MPO JPEGs with a depth map / preview, multi-image HEIC) were treated as
  animations and became flickering 2-frame GIFs. Only GIF/WebP/APNG animate now; photos are turned upright from EXIF;
  a stale .gif/.png of the same picture is removed. Reproduced and checked with test images.
- Auto-update: 3 download tries (first attempt failed with HTTP -1 on this release), aborting a half-written image
  before retrying. In source, ships with the next release.

## M6 - screen review: lighting and colour (2026-11-25)
- Yule log: the old fix (saturation + gamma 1.9) crushed the logs and back wall to black, and turned dark browns
  olive-green (RGB565 loses red's low bits before green's). Now each pixel is recoloured by brightness through a
  fire palette (black > ember red > orange > yellow > pale core). Checked in an LED model (565 + the panel
  library's CIE curve) at day (160) and night (25) brightness. Frame timing now subtracts decode + flip time, so it
  plays at its true 10 fps (it ran ~25% slow).
- Holiday countdowns show the full name ("THANKSGIVING", was "THANKSGIV"); titles over 10 characters use the
  3x5 font (up to 16).
- Planets list: full planet names ("SATURN", was "SATU"); direction + altitude in the 3x5 font.
- World clock: the day/night icon touched 5-character times ("12:42"); moved left, and the night icon is now a
  crescent instead of a notched square.
- Double pendulum: brighter trail, arms and bobs (it read as faint on the panel).
- Reviewed all 210 sim frames through the LED model; no other clipping or colour problems found.

## M7 - WiFi and more fixes (2026-11-25)
- Saved WiFi networks: if the boot scan failed (it sometimes does right after WiFi starts) no saved network was
  tried, and WiFiManager then tried only the last one before opening the setup network. Now: scan retried up to
  3x, every saved network is tried (in range strongest first, then the rest for hidden networks or a missed scan),
  a wrong password moves on after 3 s, and at boot the saved list is retried for ~2 min before the setup network
  opens (power cuts: the router comes back slower than the clock).
- WiFi drop at runtime: the screen no longer turns into "NO WIFI" while the clock still knows the time; screens keep
  running and it reconnects in the background. WiFi.reconnect() was called every 3 s, restarting attempts that
  were about to finish: now every 15 s, with a full saved-network search every 2 min. After a failed search the
  driver is pointed back at the most recent network (it was left on whichever was tried last). After 10 min
  offline, live games / last play / win probability / now playing are left out (they'd be frozen).
- Scrolling loops (fantasy points, ride waits, Jump to list) use the frame-paced wait: ~20% faster, as designed.
- Checked: phone-page setting keys all reach the settings parser; GitHub manifest has the same version as this
  build, so auto-update won't overwrite it.

## M8 - sound review (2026-11-25)
- One rule for sounds the clock plays on its own (score horns, news chime, split-flap clicks, meeting chime,
  power-up): silent in quiet hours and while the calendar / Teams / busy button says you're in a meeting or call.
  The power-up sound ignored quiet hours (3 am power blip) and nothing checked for calls. Sounds you cause
  (games, sand timer, phone-page test) always play.
- Player fades each clip in and out over 2 ms: focus, score and startup end mid-wave (a click), and a new sound
  cutting one off clicked too. Works for custom MP3s as well.
- Click sounds (flap, xp) no longer cut off a horn or chime that is playing.
- Bundled clips measured: all peak at -0.9 dBFS, average loudness ranges -6.6 (run) to -14.9 dB (flap).

## M9 - microphones: reacting screens + noise meter (2026-11-25)
- Mic task gains a level meter (125 ms average, shown as approximate dB SPL from the PGA gain; `mic.meter_offset`
  corrects it) and a loud-sound detector (a 10 ms block 18 dB over the room's slow background level, louder than
  normal speech, at most one per 2.5 s, ignoring our own speaker). Both run only while a screen asks (`micListen`).
- Pet, robot eyes and aquarium react: the pet jumps with a "!" (asleep: eyes open briefly, no z's), the eyes go wide
  with tiny pupils and snap to one side (mood 3), the fish bolt at up to 8x speed and some turn tail.
  `mic.react` (default on) in settings.
- New Noise meter screen (`cards.noise_meter`): big dB number colored by level, a word for it, max since shown,
  and the last ~64 s as a graph with 50/70/85 dB guides.
- Settings page: a `swon` switch type (on when missing), so new default-on switches don't show as off.
- Sim frames: 4A2_aquarium_dart, 9H2/9H3 noise meter, B1_eyes_startled, P10/P10b pet startled.

## M10 - display overhaul: LED colours, smarter clock, night mode, phone page (2026-11-30)
Built as 2026.11.30-1238 and pushed to GitHub main (commit bbb1387); the clock can install it with Check for update. Not yet run on the clock.
- Foundation: `test/sim/ledmodel.py` models the panel (RGB565 + the library's CIE table + brightness duty), so
  previews show what the LEDs give. `led_audit.py` (day) and `night_audit.py` (night palette, `bash
  tools/desktop_build.sh night`) flag faint detail, green glare and large bright areas. `screens_preview.png` and
  `sheet.py` now render through the model (`sheet.py --both` for day + night side by side).
  Finding: anything under ~40/255 per channel lit its LED under 2% of the time, so dark browns, greys and deep
  blues vanished (worse at night brightness 25). The old "LED model" check (M6) missed it, and the sim's
  fireplace frames were the drawn fire, not the Yule Log video the card actually plays.
- `src/palette.h/.cpp`: shared LED colours; every colour drawn passes `ledTone` in `c565`: a visibility floor
  (too-dark colours are lifted, keeping their hue) and a warm night shift. `areaSafe` caps big fills.
- Yule Log (`src/firetone.cpp`): pixels sorted by brightness and saturation into flame / brown logs / ember-red
  hearth, all above the floor; `test/sim/sim_yule.cpp` renders the real GIF frames (`45y_*`).
- Nixie clock: drawn tubes with 10x20 numerals (was 15x15 photos with ~5 px digits); only the glow breathes.
- Games: TiltyBird muted pipe greens, deeper sky, outlined score; Dodger trees, Racer verges, Simon's green pad
  and the game menu colours toned down. Robot eye whites softened. Audit: 1 of 251 frames flagged by day
  (heart eyes, a brief mood, at the glare limit), 0 of 247 at night.
- Night: `night.mode` `sun` (default) dims over 30 min after sunset + `offset_min`, back at sunrise; `hours`
  keeps the old schedule (also the fallback without a location). Brightness ramps, colours warm (`night.warm`).
- Smarter clock (`desk.cpp clockLines`): ranked bottom line (meeting / call alone; else the top two and the date
  rotate): live score, rain / UV / AQI, countdowns and holidays this week, morning high/low + first meeting,
  sunset then tomorrow's first meeting, next game, to-dos. Quiet hours show the time alone. Temperature coloured
  by value, A/P beside the time. Long lines drop to the 3x5 font instead of being cut at 7 letters.
- Rotation (`playlist.cpp curateCards`): per-screen weight / hours / months / work-hours rules with `rotation`
  overrides; filler steps aside during a live favourite or a meeting within 10 min; the clock stays longer when
  little else is on. The phone's list, Jump to and pins still see every enabled screen.
- Panel mirror + transitions: `MirroredPanel` keeps a copy of every frame; `/frame` serves it (4 KB RGB565);
  new cards fade (or slide) in, the clock's minute rolls. `display.transitions` fade | slide | off.
- Text: `fitText` (5x7, else 3x5, then cut) replaces fixed 7/10-letter cuts on messages, meeting, to-do, music,
  celebration and game status lines.
- Phone page rebuilt: Home (live panel, quick actions, to-dos, drive time), Screens (search, on/off, "when",
  Show), Settings (search, 7 groups), System (accounts, motion, panel, firmware). Save applies screen / night /
  clock / volume changes live (`settingsLiveOnly` + `applySettingsLive`); other changes restart as before.
  Checked in headless Chrome at 390 px against `tools/preview_page.py` (now mocks `/frame` and live saves).
- Tests: night schedule, palette, clock lines, curation added to `test_logic.cpp`; all desktop tests pass;
  firmware builds (53.8% flash, 31.6% RAM).
- Still to check on the clock: Yule Log browns and the nixie across the room at day and night brightness,
  TiltyBird, the sunset ramp, transitions' smoothness, `/frame` matching the panel, live save (the C++ rule
  itself was only exercised through the preview's copy of it).

### M6. Screens cut off mid-act; maze shows the time (2026-12-03)

Owner: some screens (the maze) switch to the next screen while still running; the maze should show the time.

- Cause: every animated screen ran for a fixed time (`dwell`, maze 15 s) and was cut off wherever it was. A maze round took ~10.5 s, so the second maze was always cut off half-carved.
- New `animHint` (`render5.h`): a screen reports `ANIM_BUSY` (stays past its time until done, at most 20 s more), `ANIM_DONE` (finished a whole act: leaves then if 60% of its time has passed) or `ANIM_FREE`. The three copies of the `animate` loop in `main.cpp` are now one `runAnim()`. Only the maze reports so far; other screens behave as before.
- Maze: busy until the solved path has shown 1.5 s, done at the end of the 3.3 s hold. Each round ~9.8 s, so a 15 s screen shows one complete maze. The time (12/24 h setting) is built in as solid white 3x5-cell digits in the middle rows; the maze carves around them; the colon blinks. Set when each maze starts.
- Sim (`sim5_b`) checks the busy/done sequence. Released in 2026.12.03-1743 (M7).

### M7. Release 2026.12.03-1743: safe updates, idle mode, connection reuse, refresh rate (2026-12-03)

- **Updates only move forward** (`autoupdate.cpp`): the clock installed any manifest version different from its own, so a manifest older than the clock would have rolled it back at 3 AM. Now it installs only a newer version (YYYY.MM.DD-HHMM compares as text). A deliberate rollback needs USB or a newer version number.
- **E2** was already done in an earlier release: finished games' box scores and highlights are cached, not re-downloaded.
- **E4 connection reuse** (`net.cpp`): `httpGetJson` keeps the last 3 hosts' TLS connections open (HTTP/1.1 keep-alive, idle limit 20 s), so back-to-back requests to ESPN / Yahoo / Graph skip the handshake. Chunked bodies are decoded (desktop-tested). A dropped kept connection is retried once on a fresh one. Only one task uses the pool at a time; others get a one-off HTTP/1.0 connection as before. POSTs unchanged.
- **E9 idle**: the speaker amp (`AMP_EN`) switches off after 5 s without sound and back on (over ~8 ms of silence) before the next clip. While the screen is dark (lying flat, or night brightness 0) animations run at 4 fps, and after a minute dark the data refresh runs every 5 minutes instead of continuously, except while a favorite team is live. The audio task already slept on a queue (I2).
- **M5 refresh rate**: new setting `panel.refresh` (default 120 Hz, was the library's 60), Settings > display panel > Refresh rate, takes effect after a restart. The flip waits less; very dim shades may look coarser - lower it if they do.
- All desktop tests and sims pass; firmware 2,324,864 bytes. Pushed to GitHub main; the clock installs it overnight or with Check for update. **Not yet run on the clock**: check for a click when sounds start, dim colours at 120 Hz, and that data still updates normally.
