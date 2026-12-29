#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include "types.h"
#include "tank_engine.h"
#include "tank_renderer.h"
#include "storage.h"

class NetManager {
public:
  NetManager(AppConfig& cfg, LiveStatus& status, TankEngine& engine,
             TankRenderer& renderer, StorageManager& storage);

  void begin();
  void loop();
  void requestWeatherRefresh();

private:
  void connectWifi();
  void startFallbackAp();
  void startServer();
  void syncTime();
  void updateLocalClock();
  void fetchWeather();
  WeatherKind mapWmoCode(int code);
  String buildStateJson();

  AppConfig& _cfg;
  LiveStatus& _status;
  TankEngine& _engine;
  TankRenderer& _renderer;
  StorageManager& _storage;

  WebServer _server{80};
  bool _serverStarted = false;
  bool _reconnectPending = false;
  uint32_t _reconnectAtMs = 0;
  uint32_t _lastClockMs = 0;
  uint32_t _lastWeatherMs = 0;
  bool _weatherDue = true;
};
