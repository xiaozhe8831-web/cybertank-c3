#pragma once

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"
#include "types.h"
#include "tank_engine.h"

class TankRenderer {
public:
  TankRenderer();
  bool begin();
  void setBrightness(uint8_t percent);
  void showSplash(const char* line1, const char* line2, ThemeId theme);
  void render(const TankEngine& engine, const AppConfig& cfg, const LiveStatus& status);

  static const ThemePalette& getPalette(ThemeId theme);

private:
  void renderBand(int16_t bandY, int16_t bandH, const TankEngine& engine,
                  const AppConfig& cfg, const LiveStatus& status,
                  const ThemePalette& pal, int16_t shakeX, int16_t shakeY);

  void renderWeatherScene(int16_t bandY, int16_t bandH, const TankEngine& engine,
                          const AppConfig& cfg, const LiveStatus& status,
                          const ThemePalette& pal, WeatherKind weather);
  void renderFireworksScene(int16_t bandY, int16_t bandH, const TankEngine& engine,
                            const AppConfig& cfg, const LiveStatus& status,
                            const ThemePalette& pal);
  void renderClockScene(int16_t bandY, int16_t bandH, const TankEngine& engine,
                        const AppConfig& cfg, const LiveStatus& status,
                        const ThemePalette& pal, WeatherKind weather);

  void drawBackground(int16_t bandY, int16_t bandH, const TankEngine& engine,
                      const ThemePalette& pal, WeatherKind weather, bool isNight);
  void drawNeonFloor(int16_t bandY, const TankEngine& engine, const ThemePalette& pal, int16_t sx, int16_t sy);
  void drawCrystalDecor(int16_t bandY, const TankEngine& engine, const ThemePalette& pal, int16_t sx, int16_t sy);
  void drawKelp(int16_t bandY, const TankEngine& engine, const ThemePalette& pal, int16_t sx, int16_t sy);
  void drawFish(int16_t bandY, const FishEntity& f, const ThemePalette& pal, float t, int16_t sx, int16_t sy);
  void drawWeather(int16_t bandY, const TankEngine& engine, const ThemePalette& pal, WeatherKind weather, int16_t sx, int16_t sy);
  void drawHud(int16_t bandY, const TankEngine& engine, const AppConfig& cfg, const LiveStatus& status,
               const ThemePalette& pal, WeatherKind weather);
  void applyPostFx(int16_t bandY, int16_t bandH, const TankEngine& engine, bool glitchFx, uint8_t lightningAlpha);

  Adafruit_ST7789 _tft;
  GFXcanvas16* _band = nullptr;
  uint8_t _currentBrightness = 85;
};
