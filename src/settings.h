// settings.h - load/save /config.json on the microSD card.
#pragma once
#include <ArduinoJson.h>
#include "model.h"

bool sdBegin();
bool loadSettings(const char *path = "/config.json");
// Saving from the phone page: true if only the live parts changed (what's on screen and when, brightness, night,
// volume), so the clock can take them over without restarting
bool settingsLiveOnly(const JsonDocument &oldDoc, const JsonDocument &newDoc);
void applySettingsLive(JsonDocument &d);
String readConfigText(const char *path = "/config.json");
bool writeConfigText(const String &json, const char *path = "/config.json");
