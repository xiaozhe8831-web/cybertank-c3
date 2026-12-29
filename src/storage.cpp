#include "storage.h"
#include <Preferences.h>

static const char* kNamespace = "cybertank";

void StorageManager::load(AppConfig& cfg) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) {
    return;
  }

  uint8_t scene = prefs.getUChar("scene", static_cast<uint8_t>(cfg.scene));
  if (scene < static_cast<uint8_t>(SceneId::COUNT)) {
    cfg.scene = static_cast<SceneId>(scene);
  }

  uint8_t theme = prefs.getUChar("theme", static_cast<uint8_t>(cfg.theme));
  if (theme < static_cast<uint8_t>(ThemeId::COUNT)) {
    cfg.theme = static_cast<ThemeId>(theme);
  }

  cfg.fishCount = constrain(prefs.getUChar("fish", cfg.fishCount), 1, MAX_FISH);
  cfg.brightness = constrain(prefs.getUChar("bright", cfg.brightness), 10, 100);

  uint8_t wm = prefs.getUChar("wmode", static_cast<uint8_t>(cfg.weatherMode));
  if (wm < static_cast<uint8_t>(WeatherMode::COUNT)) {
    cfg.weatherMode = static_cast<WeatherMode>(wm);
  }

  cfg.showHud = prefs.getBool("hud", cfg.showHud);
  cfg.glitchFx = prefs.getBool("glitch", cfg.glitchFx);

  String ssid = prefs.getString("ssid", "");
  String pass = prefs.getString("pass", "");
  strlcpy(cfg.wifiSsid, ssid.c_str(), sizeof(cfg.wifiSsid));
  strlcpy(cfg.wifiPass, pass.c_str(), sizeof(cfg.wifiPass));

  cfg.latitude = prefs.getFloat("lat", cfg.latitude);
  cfg.longitude = prefs.getFloat("lon", cfg.longitude);
  cfg.tzOffsetHours = prefs.getChar("tz", cfg.tzOffsetHours);

  prefs.end();
}

void StorageManager::save(const AppConfig& cfg) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) {
    return;
  }

  prefs.putUChar("scene", static_cast<uint8_t>(cfg.scene));
  prefs.putUChar("theme", static_cast<uint8_t>(cfg.theme));
  prefs.putUChar("fish", cfg.fishCount);
  prefs.putUChar("bright", cfg.brightness);
  prefs.putUChar("wmode", static_cast<uint8_t>(cfg.weatherMode));
  prefs.putBool("hud", cfg.showHud);
  prefs.putBool("glitch", cfg.glitchFx);
  prefs.putString("ssid", cfg.wifiSsid);
  prefs.putString("pass", cfg.wifiPass);
  prefs.putFloat("lat", cfg.latitude);
  prefs.putFloat("lon", cfg.longitude);
  prefs.putChar("tz", cfg.tzOffsetHours);

  prefs.end();
}
