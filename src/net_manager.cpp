#include "net_manager.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include "config.h"
#include "web_ui.h"

NetManager::NetManager(AppConfig& cfg, LiveStatus& status, TankEngine& engine,
                       TankRenderer& renderer, StorageManager& storage)
  : _cfg(cfg), _status(status), _engine(engine), _renderer(renderer), _storage(storage) {}

void NetManager::begin() {
  WiFi.mode(WIFI_STA);
  if (strlen(_cfg.wifiSsid) > 0) {
    connectWifi();
  } else {
    startFallbackAp();
  }
  startServer();
}

void NetManager::connectWifi() {
  _status.wifiConnected = false;
  _status.apActive = false;

  WiFi.disconnect(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(MDNS_HOSTNAME);
  WiFi.begin(_cfg.wifiSsid, _cfg.wifiPass);

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
    delay(150);
  }

  if (WiFi.status() == WL_CONNECTED) {
    _status.wifiConnected = true;
    strlcpy(_status.ip, WiFi.localIP().toString().c_str(), sizeof(_status.ip));
    if (MDNS.begin(MDNS_HOSTNAME)) {
      MDNS.addService("http", "tcp", 80);
    }
    syncTime();
    _weatherDue = true;
    Serial.printf("[NET] Wi-Fi connected: %s (http://%s.local)\n", _status.ip, MDNS_HOSTNAME);
  } else {
    Serial.println("[NET] Wi-Fi connect failed, starting fallback AP...");
    startFallbackAp();
  }
}

void NetManager::startFallbackAp() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  _status.wifiConnected = false;
  _status.apActive = true;
  strlcpy(_status.ip, WiFi.softAPIP().toString().c_str(), sizeof(_status.ip));
  Serial.printf("[NET] AP started: SSID=%s PASS=%s IP=%s\n", AP_SSID, AP_PASSWORD, _status.ip);
}

void NetManager::syncTime() {
  long gmtOffsetSec = static_cast<long>(_cfg.tzOffsetHours) * 3600L;
  configTime(gmtOffsetSec, 0, "pool.ntp.org", "time.nist.gov", "ntp.aliyun.com");
}

void NetManager::updateLocalClock() {
  struct tm ti;
  if (getLocalTime(&ti, 5)) {
    _status.timeSynced = true;
    _status.year = ti.tm_year + 1900;
    _status.month = ti.tm_mon + 1;
    _status.day = ti.tm_mday;
    _status.wday = ti.tm_wday;
    _status.hour = ti.tm_hour;
    _status.minute = ti.tm_min;
    _status.second = ti.tm_sec;
  }
}

WeatherKind NetManager::mapWmoCode(int code) {
  if (code == 0 || code == 1) return WeatherKind::CLEAR;
  if (code == 2 || code == 3 || code == 45 || code == 48) return WeatherKind::CLOUDY;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return WeatherKind::SNOW;
  if (code >= 95) return WeatherKind::STORM;
  return WeatherKind::RAIN;
}

void NetManager::fetchWeather() {
  if (!_status.wifiConnected) return;

  char url[224];
  snprintf(url, sizeof(url),
           "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,relative_humidity_2m,wind_speed_10m,weather_code&timezone=auto",
           _cfg.latitude, _cfg.longitude);

  HTTPClient http;
  http.setConnectTimeout(4500);
  http.setTimeout(5000);
  if (!http.begin(url)) return;

  int httpCode = http.GET();
  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload);
    if (!err && doc["current"].is<JsonObject>()) {
      _status.tempC = doc["current"]["temperature_2m"] | _status.tempC;
      _status.humidity = doc["current"]["relative_humidity_2m"] | _status.humidity;
      _status.windKmh = doc["current"]["wind_speed_10m"] | _status.windKmh;
      _status.wmoCode = doc["current"]["weather_code"] | 0;
      _status.apiWeather = mapWmoCode(_status.wmoCode);
      _status.weatherValid = true;
      Serial.printf("[WEATHER] %.1fC RH=%.0f%% WIND=%.1f WMO=%d -> %s\n",
                    _status.tempC, _status.humidity, _status.windKmh,
                    _status.wmoCode, weatherLabel(_status.apiWeather));
    }
  } else {
    Serial.printf("[WEATHER] HTTP failed: %d\n", httpCode);
  }
  http.end();
}

void NetManager::requestWeatherRefresh() {
  _weatherDue = true;
}

String NetManager::buildStateJson() {
  JsonDocument doc;
  char clockBuf[12];
  if (_status.timeSynced) {
    snprintf(clockBuf, sizeof(clockBuf), "%02u:%02u", _status.hour, _status.minute);
  } else {
    snprintf(clockBuf, sizeof(clockBuf), "--:--");
  }

  WeatherKind w = _engine.activeWeather(_cfg, _status);
  doc["wifiConnected"] = _status.wifiConnected;
  doc["apActive"] = _status.apActive;
  doc["ip"] = _status.ip;
  doc["time"] = clockBuf;
  doc["weather"] = weatherLabel(w);
  doc["temp"] = _status.tempC;
  doc["humidity"] = _status.humidity;
  doc["wind"] = _status.windKmh;
  doc["happiness"] = _status.happiness;
  doc["hunger"] = _status.hunger;
  doc["feedCount"] = _status.feedCount;
  doc["knockCount"] = _status.knockCount;
  doc["launchCount"] = _status.launchCount;
  doc["scene"] = static_cast<uint8_t>(_cfg.scene);
  doc["theme"] = static_cast<uint8_t>(_cfg.theme);
  doc["fishCount"] = _cfg.fishCount;
  doc["brightness"] = _cfg.brightness;
  doc["weatherMode"] = static_cast<uint8_t>(_cfg.weatherMode);
  doc["showHud"] = _cfg.showHud;
  doc["glitchFx"] = _cfg.glitchFx;
  doc["ssid"] = _cfg.wifiSsid;
  doc["lat"] = _cfg.latitude;
  doc["lon"] = _cfg.longitude;
  doc["tz"] = _cfg.tzOffsetHours;

  String out;
  serializeJson(doc, out);
  return out;
}

void NetManager::startServer() {
  if (_serverStarted) return;

  _server.on("/", HTTP_GET, [this]() {
    _server.send_P(200, "text/html; charset=utf-8", kWebUiHtml);
  });

  _server.on("/api/state", HTTP_GET, [this]() {
    _server.send(200, "application/json", buildStateJson());
  });

  _server.on("/api/action", HTTP_POST, [this]() {
    JsonDocument doc;
    if (!deserializeJson(doc, _server.arg("plain"))) {
      const char* cmd = doc["cmd"] | "";
      if (strcmp(cmd, "feed") == 0) {
        _cfg.scene = SceneId::TANK;
        _engine.feed(5, _status);
      } else if (strcmp(cmd, "knock") == 0) {
        _cfg.scene = SceneId::TANK;
        _engine.knock(TANK_W * 0.5f, TANK_H * 0.5f, _status);
      } else if (strcmp(cmd, "firework") == 0) {
        _cfg.scene = SceneId::FIREWORKS;
        _engine.launchFirework(3, _status);
      } else if (strcmp(cmd, "lantern") == 0) {
        _cfg.scene = SceneId::FIREWORKS;
        _engine.releaseLanterns(4);
      } else if (strcmp(cmd, "refresh") == 0) {
        _weatherDue = true;
      }
    }
    _server.send(200, "application/json", buildStateJson());
  });

  _server.on("/api/config", HTTP_POST, [this]() {
    JsonDocument doc;
    if (!deserializeJson(doc, _server.arg("plain"))) {
      if (doc["scene"].is<int>()) {
        int s = constrain(doc["scene"].as<int>(), 0, static_cast<int>(SceneId::COUNT) - 1);
        _cfg.scene = static_cast<SceneId>(s);
        _engine.triggerGlitch(0.18f);
        if (_cfg.scene == SceneId::FIREWORKS) {
          _engine.launchFirework(2, _status);
        }
      }
      if (doc["theme"].is<int>()) {
        int t = constrain(doc["theme"].as<int>(), 0, static_cast<int>(ThemeId::COUNT) - 1);
        _cfg.theme = static_cast<ThemeId>(t);
        _engine.triggerGlitch(0.16f);
      }
      if (doc["fishCount"].is<int>()) {
        _cfg.fishCount = constrain(doc["fishCount"].as<int>(), 1, MAX_FISH);
        _engine.setFishCount(_cfg.fishCount);
      }
      if (doc["brightness"].is<int>()) {
        _cfg.brightness = constrain(doc["brightness"].as<int>(), 10, 100);
        _renderer.setBrightness(_cfg.brightness);
      }
      if (doc["weatherMode"].is<int>()) {
        int wm = constrain(doc["weatherMode"].as<int>(), 0, static_cast<int>(WeatherMode::COUNT) - 1);
        _cfg.weatherMode = static_cast<WeatherMode>(wm);
        if (_cfg.weatherMode == WeatherMode::AUTO) _weatherDue = true;
      }
      if (doc["showHud"].is<bool>()) {
        _cfg.showHud = doc["showHud"].as<bool>();
      }
      if (doc["glitchFx"].is<bool>()) {
        _cfg.glitchFx = doc["glitchFx"].as<bool>();
      }
      _storage.save(_cfg);
    }
    _server.send(200, "application/json", buildStateJson());
  });

  _server.on("/api/network", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, _server.arg("plain"))) {
      _server.send(400, "application/json", "{\"ok\":false,\"msg\":\"JSON错误\"}");
      return;
    }
    bool wifiChanged = false;
    if (doc["ssid"].is<const char*>()) {
      const char* newSsid = doc["ssid"].as<const char*>();
      if (strcmp(newSsid, _cfg.wifiSsid) != 0) {
        strlcpy(_cfg.wifiSsid, newSsid, sizeof(_cfg.wifiSsid));
        wifiChanged = true;
      }
    }
    if (doc["pass"].is<const char*>()) {
      const char* newPass = doc["pass"].as<const char*>();
      if (strlen(newPass) > 0) {
        strlcpy(_cfg.wifiPass, newPass, sizeof(_cfg.wifiPass));
        wifiChanged = true;
      }
    }
    if (doc["lat"].is<float>() || doc["lat"].is<double>()) {
      _cfg.latitude = doc["lat"].as<float>();
      _weatherDue = true;
    }
    if (doc["lon"].is<float>() || doc["lon"].is<double>()) {
      _cfg.longitude = doc["lon"].as<float>();
      _weatherDue = true;
    }
    if (doc["tz"].is<int>()) {
      _cfg.tzOffsetHours = static_cast<int8_t>(constrain(doc["tz"].as<int>(), -12, 14));
      if (_status.wifiConnected) syncTime();
    }

    _storage.save(_cfg);

    if (wifiChanged) {
      _reconnectPending = true;
      _reconnectAtMs = millis() + 900;
      _server.send(200, "application/json", "{\"ok\":true,\"msg\":\"已保存，正在重连 Wi-Fi\"}");
    } else {
      _server.send(200, "application/json", "{\"ok\":true,\"msg\":\"位置与时区已更新\"}");
    }
  });

  _server.begin();
  _serverStarted = true;
}

void NetManager::loop() {
  if (_serverStarted) {
    _server.handleClient();
  }

  uint32_t now = millis();

  if (_reconnectPending && now >= _reconnectAtMs) {
    _reconnectPending = false;
    if (strlen(_cfg.wifiSsid) > 0) {
      connectWifi();
    } else {
      startFallbackAp();
    }
  }

  if (now - _lastClockMs >= 1000) {
    _lastClockMs = now;
    if (_status.wifiConnected) {
      if (WiFi.status() != WL_CONNECTED) {
        _status.wifiConnected = false;
      } else {
        updateLocalClock();
      }
    }
  }

  if (_status.wifiConnected && (_weatherDue || (now - _lastWeatherMs) >= WEATHER_REFRESH_MS)) {
    _weatherDue = false;
    _lastWeatherMs = now;
    fetchWeather();
  }
}
