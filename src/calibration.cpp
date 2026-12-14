#include "calibration.h"
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "audio.h"
#include "calibration_page.h"
#include "config.h"

namespace calibration {

namespace {

// ------------------------------------------------------------------ saved thresholds
// test mode keeps its own copy, so bench distances never follow the board to the install.
constexpr const char* STORE_NAME = TEST_MODE ? "cal-test" : "cal";
constexpr const char* KEY_ENTER = "enter";
constexpr const char* KEY_EXIT = "exit";
constexpr const char* SOUND_STORE_NAME = "sound";   // volume is shared by test mode and the install
constexpr const char* KEY_VOLUME = "volume";

constexpr Thresholds DEFAULTS{NEAR_CM, NEAR_CM + NEAR_HYST_CM};

WebServer g_server(80);
Preferences g_store;
Presence* g_presence = nullptr;
const Ultrasonic* g_ultrasonic = nullptr;
uint8_t g_volume = DEFAULT_VOLUME_PERCENT;

Thresholds loadThresholds() {
  g_store.begin(STORE_NAME, false);   // read-write, so the first boot creates it
  const Thresholds saved{g_store.getFloat(KEY_ENTER, DEFAULTS.enterCm), g_store.getFloat(KEY_EXIT, DEFAULTS.exitCm)};
  g_store.end();
  return saved.valid() ? saved : DEFAULTS;
}

void apply(const Thresholds& t) {
  g_presence->setThresholds(t);
  LOG("thresholds: near under %.0f cm, gone over %.0f cm\n", t.enterCm, t.exitCm);
}

void loadVolume() {
  g_store.begin(SOUND_STORE_NAME, false);
  g_volume = g_store.getUChar(KEY_VOLUME, DEFAULT_VOLUME_PERCENT);
  g_store.end();
  audio::setVolume(g_volume);
}

// ------------------------------------------------------------------ routes

void sendPage() { g_server.send_P(200, "text/html", CALIBRATION_PAGE); }

void sendStatus() {
  const float cm = g_ultrasonic->distanceCm();
  const Thresholds t = g_presence->thresholds();
  char distance[8] = "null";   // stays null when nothing echoes
  if (cm < US_NO_ECHO_CM) snprintf(distance, sizeof(distance), "%.0f", cm);

  char json[128];
  snprintf(json, sizeof(json), "{\"cm\":%s,\"near\":%s,\"enter\":%.0f,\"exit\":%.0f,\"volume\":%u}", distance,
           g_presence->present() ? "true" : "false", t.enterCm, t.exitCm, g_volume);
  g_server.send(200, "application/json", json);
}

void save() {
  const Thresholds wanted{g_server.arg(KEY_ENTER).toFloat(), g_server.arg(KEY_EXIT).toFloat()};
  if (!wanted.valid()) {
    g_server.send(400, "text/plain", "not saved: the gone distance must be at least 5 cm past the near one");
    return;
  }
  g_store.begin(STORE_NAME, false);
  g_store.putFloat(KEY_ENTER, wanted.enterCm);
  g_store.putFloat(KEY_EXIT, wanted.exitCm);
  g_store.end();
  apply(wanted);
  g_server.send(200, "text/plain", "saved");
}

void reset() {
  g_store.begin(STORE_NAME, false);
  g_store.clear();
  g_store.end();
  apply(DEFAULTS);
  g_server.send(200, "text/plain", "defaults restored");
}

void saveVolume() {
  g_volume = constrain(g_server.arg(KEY_VOLUME).toInt(), 0L, 100L);
  audio::setVolume(g_volume);
  g_store.begin(SOUND_STORE_NAME, false);
  g_store.putUChar(KEY_VOLUME, g_volume);
  g_store.end();
  g_server.send(200, "text/plain", "volume saved");
}

}  // namespace

void begin(Presence& presence, const Ultrasonic& ultrasonic) {
  g_presence = &presence;
  g_ultrasonic = &ultrasonic;
  apply(loadThresholds());
  loadVolume();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // short range is enough, and it keeps the s2 stable

  g_server.on("/", HTTP_GET, sendPage);
  g_server.on("/status", HTTP_GET, sendStatus);
  g_server.on("/save", HTTP_POST, save);
  g_server.on("/reset", HTTP_POST, reset);
  g_server.on("/volume", HTTP_POST, saveVolume);
  g_server.begin();
  LOG("calibration: join '%s', open http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

void handle() { g_server.handleClient(); }

}  // namespace calibration
