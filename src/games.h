// games.h - tilt games for the accelerometer: Dodger (fly a plane through the trees), TiltyBird, MarbleRun,
// Catch, Breakout, Racer, Balance, Pong, Simon, Lander, Reaction and Blockfall (portrait only). Each game is a little state machine driven 30 times a second.
// Without an accelerometer each game has an autopilot, so it can still be shown off (and tested).
#pragma once
#include <Arduino.h>

enum GameId { G_DODGER, G_BIRD, G_MARBLE, G_CATCH, G_BREAKOUT, G_RACER, G_BALANCE, G_PONG, G_SIMON, G_LANDER, G_REACTION, G_BLOCKFALL,
              G_COUNT };

// sound effects the games ask for (synthesized by sound.cpp soundPlaySfx, no SD card files needed)
enum GameSfx { SFX_NONE, SFX_TICK, SFX_START, SFX_POINT, SFX_BIG, SFX_BOUNCE, SFX_BRICK, SFX_HIT, SFX_CRASH,
               SFX_THRUST, SFX_DROP, SFX_SIMON0, SFX_SIMON1, SFX_SIMON2, SFX_SIMON3, SFX_WRONG, SFX_GO, SFX_BEST,
               SFX_COUNT };
int gameTakeSfx();  // the sound the last gameStep asked for (SFX_NONE if none); cleared by reading

struct GameInput {
  float roll = 0;   // -1..1: tilt toward the right edge = positive
  float pitch = 0;  // -1..1: lean the top back (away from you) = positive, relative to how it stood at the start
  bool tap = false;
};

const char *gameName(int id);   // "DODGER"
const char *gameHint(int id);   // "TILT TO BANK"
bool gameIsPortrait(int id);   // true for games drawn 32 wide x 64 tall (the caller rotates the panel first)
void gameReset(int id, uint32_t seed);
bool gameStep(int id, const GameInput &in);   // one frame (1/30 s); false = game over
void gameDraw(int id, int frame);
int gameScore(int id);
GameInput gameAutopilot(int id);              // a simple player, for demos without an accelerometer

void drawGameMenu(int sel, int best, int frame);
void drawGameReady(int id, int frame);
void drawGameOver(int id, int score, int best, bool newBest, int frame);
