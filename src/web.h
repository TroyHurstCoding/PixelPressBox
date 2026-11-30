// web.h - settings page at http://pixelpressbox.local (edit config, test sounds, restart).
#pragma once
#include <Arduino.h>
#include "model.h"

#include "version.h"  // FW_VERSION, shown on the phone page and in the log

void webBegin();
void webLoop();
// set by the web page, consumed by the main loop
extern volatile bool webWantsRestart;
extern volatile bool webSettingsApplied;
extern String webTestSound;  // e.g. "td" or "LV_td"
extern volatile bool webNext;       // "Next" button on the phone page
extern volatile bool webToggleFav;  // "Favorites only" button

// desk clock controls from the phone page
extern volatile int webBusyMode;    // -1 = no change, else BusyMode (0 auto, 1 busy, 2 free)
extern volatile int webFocusCmd;    // -1 = no change, 0 = stop, N = start an N-minute focus timer
extern volatile bool webMsLogin;    // "Sign in to Outlook" pressed
extern volatile bool webDeskChanged;// to-do list edited -> rebuild cards
extern String webStatusLine;        // shown at the top of the phone page (set by the main loop)
// pin one card (or "" = rotate through all). Set by the phone page, applied by the main loop.
extern String webPinRequest;
extern volatile bool webPinChanged;
// show one card now without pinning it (/jump?k=drive). Applied by the main loop.
extern String webJumpRequest;
extern volatile bool webJumpChanged;
// drive time for the phone page: numbers plus, when there are none, why (set by netTask under the data lock)
extern String webDriveJson;
extern volatile bool webDriveRefresh;  // /drive?refresh=1: ask TomTom again now
extern volatile bool webCheckUpdate;  // "Check for update" pressed
extern volatile int webGameCmd;       // -2 nothing, -1 stop the game, 0..6 play that game, 99 open the games menu
extern volatile int webSandCmd;       // -1 nothing, 0 stop the sand timer, N start an N-second one
extern String webPickemJson;          // this week's games for the pick'em picker (set by the main loop)
extern String webCardsJson;         // {"pinned":"...","cards":[{"k":"clock","l":"Clock"},...]} (set by the main loop)
