#pragma once

#include <Arduino.h>
#include "config.h"

enum class ThemeId : uint8_t {
  CYBER  = 0,
  TOKYO  = 1,
  MATRIX = 2,
  ABYSS  = 3,
  SUNSET = 4,
  COUNT  = 5
};

enum class WeatherMode : uint8_t {
  AUTO   = 0,
  CLEAR  = 1,
  CLOUDY = 2,
  RAIN   = 3,
  STORM  = 4,
  SNOW   = 5,
  COUNT  = 6
};

enum class WeatherKind : uint8_t {
  CLEAR  = 0,
  CLOUDY = 1,
  RAIN   = 2,
  STORM  = 3,
  SNOW   = 4
};

enum class FishSpecies : uint8_t {
  TETRA = 0,  // 霓虹灯鱼：灵巧流线
  KOI   = 1,  // 赛博锦鲤：优雅花斑
  ANGEL = 2,  // 全息神仙：高鳍三角
  DRONE = 3,  // 故障机械：方形发光
  SHARK = 4   // 赛博鲨鱼：霸气巡游
};

enum class FishState : uint8_t {
  CRUISE = 0,
  SEEK   = 1,
  SCARED = 2
};

enum class SceneId : uint8_t {
  TANK      = 0,  // 赛博鱼缸（鲨鱼巡游）
  WEATHER   = 1,  // 赛博天气站
  FIREWORKS = 2,  // 赛博烟花与孔明灯
  CLOCK     = 3,  // 赛博矩阵时钟
  COUNT     = 4
};

struct ThemePalette {
  const char* name;
  uint16_t topBg;
  uint16_t midBg;
  uint16_t botBg;
  uint16_t grid;
  uint16_t gridHi;
  uint16_t kelpA;
  uint16_t kelpB;
  uint16_t crystal;
  uint16_t hud;
  uint16_t hudDim;
  uint16_t accent;
  uint16_t fishColors[4];
  uint16_t fishAccents[4];
  uint16_t food;
  uint16_t bubble;
  uint16_t rain;
};

struct AppConfig {
  SceneId scene          = SceneId::TANK;
  ThemeId theme          = ThemeId::CYBER;
  uint8_t fishCount      = DEFAULT_FISH_COUNT;
  uint8_t brightness     = 85;  // 10 - 100
  WeatherMode weatherMode = WeatherMode::AUTO;
  bool showHud           = true;
  bool glitchFx          = true;

  char wifiSsid[33]      = "";
  char wifiPass[65]      = "";
  float latitude         = DEFAULT_LATITUDE;
  float longitude        = DEFAULT_LONGITUDE;
  int8_t tzOffsetHours   = DEFAULT_TZ_OFFSET;
};

struct LiveStatus {
  bool wifiConnected     = false;
  bool apActive          = false;
  char ip[20]            = "0.0.0.0";
  bool timeSynced        = false;
  uint16_t year          = 2026;
  uint8_t month          = 12;
  uint8_t day            = 28;
  uint8_t wday           = 1;  // 0=Sun .. 6=Sat
  uint8_t hour           = 21;
  uint8_t minute         = 30;
  uint8_t second         = 0;
  bool weatherValid      = false;
  WeatherKind apiWeather = WeatherKind::CLEAR;
  float tempC            = 24.0f;
  float humidity         = 62.0f;
  float windKmh          = 11.0f;
  int wmoCode            = 0;
  uint32_t feedCount     = 0;
  uint32_t knockCount    = 0;
  uint32_t launchCount   = 0;
  uint8_t happiness      = 88; // 0-100
  uint8_t hunger         = 25; // 0-100 (higher = hungrier)
  uint32_t lastFeedMs    = 0;
};

inline const char* sceneName(SceneId s) {
  switch (s) {
    case SceneId::TANK:      return "TANK";
    case SceneId::WEATHER:   return "WEATHER";
    case SceneId::FIREWORKS: return "FIREWORKS";
    case SceneId::CLOCK:     return "CLOCK";
    default:                 return "TANK";
  }
}

inline const char* themeName(ThemeId t) {
  switch (t) {
    case ThemeId::CYBER:  return "CYBER";
    case ThemeId::TOKYO:  return "TOKYO";
    case ThemeId::MATRIX: return "MATRIX";
    case ThemeId::ABYSS:  return "ABYSS";
    case ThemeId::SUNSET: return "SUNSET";
    default:              return "CYBER";
  }
}

inline const char* weatherLabel(WeatherKind w) {
  switch (w) {
    case WeatherKind::CLEAR:  return "CLR";
    case WeatherKind::CLOUDY: return "CLD";
    case WeatherKind::RAIN:   return "RAIN";
    case WeatherKind::STORM:  return "STRM";
    case WeatherKind::SNOW:   return "SNOW";
    default:                  return "CLR";
  }
}

inline const char* weatherModeName(WeatherMode m) {
  switch (m) {
    case WeatherMode::AUTO:   return "auto";
    case WeatherMode::CLEAR:  return "clear";
    case WeatherMode::CLOUDY: return "cloudy";
    case WeatherMode::RAIN:   return "rain";
    case WeatherMode::STORM:  return "storm";
    case WeatherMode::SNOW:   return "snow";
    default:                  return "auto";
  }
}
