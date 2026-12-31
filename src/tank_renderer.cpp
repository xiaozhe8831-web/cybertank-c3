#include "tank_renderer.h"
#include <SPI.h>
#include <math.h>

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static inline uint16_t blend565(uint16_t a, uint16_t b, uint8_t t) {
  uint32_t ar = (a >> 11) & 0x1F;
  uint32_t ag = (a >> 5) & 0x3F;
  uint32_t ab = a & 0x1F;
  uint32_t br = (b >> 11) & 0x1F;
  uint32_t bg = (b >> 5) & 0x3F;
  uint32_t bb = b & 0x1F;
  uint32_t rr = (ar * (255 - t) + br * t) >> 8;
  uint32_t rg = (ag * (255 - t) + bg * t) >> 8;
  uint32_t rb = (ab * (255 - t) + bb * t) >> 8;
  return static_cast<uint16_t>((rr << 11) | (rg << 5) | rb);
}

static inline uint16_t scale565(uint16_t c, uint8_t scale) {
  uint32_t r = (((c >> 11) & 0x1F) * scale) >> 8;
  uint32_t g = (((c >> 5) & 0x3F) * scale) >> 8;
  uint32_t b = ((c & 0x1F) * scale) >> 8;
  return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

static const ThemePalette kPalettes[static_cast<uint8_t>(ThemeId::COUNT)] = {
  // CYBER
  {
    "CYBER",
    rgb565(4, 18, 44),    rgb565(6, 10, 28),    rgb565(12, 4, 24),
    rgb565(0, 110, 150),  rgb565(0, 240, 255),
    rgb565(0, 185, 165),  rgb565(180, 30, 165),
    rgb565(0, 230, 255),
    rgb565(0, 245, 255),  rgb565(18, 95, 120),
    rgb565(255, 42, 168),
    { rgb565(0, 245, 255), rgb565(255, 64, 178), rgb565(60, 255, 170), rgb565(255, 198, 40) },
    { rgb565(255, 64, 178), rgb565(255, 240, 120), rgb565(0, 210, 255), rgb565(0, 255, 255) },
    rgb565(255, 225, 60),
    rgb565(135, 245, 255),
    rgb565(90, 225, 255)
  },
  // TOKYO
  {
    "TOKYO",
    rgb565(26, 8, 42),    rgb565(16, 6, 30),    rgb565(8, 4, 18),
    rgb565(150, 28, 105), rgb565(255, 68, 168),
    rgb565(255, 92, 145), rgb565(255, 165, 60),
    rgb565(255, 80, 160),
    rgb565(255, 105, 180),rgb565(120, 42, 85),
    rgb565(255, 190, 50),
    { rgb565(255, 110, 175), rgb565(255, 155, 40), rgb565(255, 240, 210), rgb565(90, 230, 255) },
    { rgb565(255, 230, 120), rgb565(255, 60, 90), rgb565(255, 65, 120), rgb565(255, 80, 170) },
    rgb565(255, 200, 70),
    rgb565(255, 185, 220),
    rgb565(255, 105, 185)
  },
  // MATRIX
  {
    "MATRIX",
    rgb565(2, 22, 10),    rgb565(1, 12, 6),     rgb565(0, 6, 3),
    rgb565(0, 95, 38),    rgb565(45, 255, 110),
    rgb565(0, 195, 78),   rgb565(115, 255, 70),
    rgb565(60, 255, 125),
    rgb565(65, 255, 120), rgb565(16, 95, 38),
    rgb565(190, 255, 70),
    { rgb565(55, 255, 120), rgb565(165, 255, 60), rgb565(0, 225, 165), rgb565(215, 255, 160) },
    { rgb565(220, 255, 180), rgb565(0, 200, 90), rgb565(140, 255, 90), rgb565(255, 255, 90) },
    rgb565(210, 255, 95),
    rgb565(140, 255, 175),
    rgb565(45, 240, 105)
  },
  // ABYSS
  {
    "ABYSS",
    rgb565(4, 24, 52),    rgb565(2, 14, 34),    rgb565(2, 6, 18),
    rgb565(15, 72, 125),  rgb565(60, 205, 255),
    rgb565(0, 175, 195),  rgb565(45, 120, 255),
    rgb565(80, 235, 245),
    rgb565(110, 225, 255),rgb565(24, 78, 110),
    rgb565(255, 115, 95),
    { rgb565(85, 235, 255), rgb565(255, 125, 105), rgb565(140, 175, 255), rgb565(80, 255, 210) },
    { rgb565(255, 255, 255), rgb565(255, 220, 140), rgb565(80, 245, 255), rgb565(255, 120, 120) },
    rgb565(255, 190, 110),
    rgb565(165, 235, 255),
    rgb565(135, 215, 255)
  },
  // SUNSET
  {
    "SUNSET",
    rgb565(56, 18, 48),   rgb565(28, 10, 42),   rgb565(12, 6, 26),
    rgb565(155, 50, 120), rgb565(255, 128, 70),
    rgb565(255, 105, 85), rgb565(175, 65, 235),
    rgb565(255, 180, 65),
    rgb565(255, 200, 90), rgb565(125, 58, 78),
    rgb565(0, 240, 255),
    { rgb565(255, 140, 60), rgb565(255, 70, 170), rgb565(255, 225, 80), rgb565(0, 235, 255) },
    { rgb565(255, 245, 180), rgb565(255, 190, 60), rgb565(255, 85, 150), rgb565(255, 120, 210) },
    rgb565(255, 240, 130),
    rgb565(255, 205, 195),
    rgb565(255, 145, 115)
  }
};

TankRenderer::TankRenderer()
  : _tft(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST) {}

const ThemePalette& TankRenderer::getPalette(ThemeId theme) {
  uint8_t idx = static_cast<uint8_t>(theme);
  if (idx >= static_cast<uint8_t>(ThemeId::COUNT)) idx = 0;
  return kPalettes[idx];
}

bool TankRenderer::begin() {
  SPI.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);

  _tft.init(TFT_WIDTH, TFT_HEIGHT);
  _tft.setSPISpeed(TFT_SPI_FREQ);
  _tft.setRotation(TFT_ROTATION);
  _tft.invertDisplay(TFT_INVERT_COLORS);
  _tft.fillScreen(ST77XX_BLACK);

#if PIN_TFT_BL >= 0
  #if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcAttach(PIN_TFT_BL, 5000, 8);
  #else
    ledcSetup(0, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, 0);
  #endif
  setBrightness(_currentBrightness);
#endif

  _band = new GFXcanvas16(TANK_W, BAND_HEIGHT);
  if (!_band || !_band->getBuffer()) {
    return false;
  }
  _band->setTextWrap(false);
  return true;
}

void TankRenderer::setBrightness(uint8_t percent) {
  _currentBrightness = constrain(percent, 10, 100);
#if PIN_TFT_BL >= 0
  uint32_t duty = map(_currentBrightness, 0, 100, 0, 255);
  #if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(PIN_TFT_BL, duty);
  #else
    ledcWrite(0, duty);
  #endif
#endif
}

void TankRenderer::showSplash(const char* line1, const char* line2, ThemeId theme) {
  const ThemePalette& pal = getPalette(theme);
  _tft.fillScreen(pal.midBg);

  _tft.drawRect(8, 8, TANK_W - 16, TANK_H - 16, pal.hudDim);
  _tft.drawFastHLine(20, TANK_H / 2 - 22, TANK_W - 40, pal.accent);
  _tft.drawFastHLine(20, TANK_H / 2 + 28, TANK_W - 40, pal.hud);

  _tft.setTextColor(pal.hud);
  _tft.setTextSize(2);
  int16_t x1 = (TANK_W - static_cast<int16_t>(strlen(line1)) * 12) / 2;
  _tft.setCursor(max<int16_t>(10, x1), TANK_H / 2 - 10);
  _tft.print(line1);

  _tft.setTextColor(pal.accent);
  _tft.setTextSize(1);
  int16_t x2 = (TANK_W - static_cast<int16_t>(strlen(line2)) * 6) / 2;
  _tft.setCursor(max<int16_t>(10, x2), TANK_H / 2 + 12);
  _tft.print(line2);
}

void TankRenderer::render(const TankEngine& engine, const AppConfig& cfg, const LiveStatus& status) {
  if (!_band) return;

  const ThemePalette& pal = getPalette(cfg.theme);

  int16_t shakeX = 0;
  int16_t shakeY = 0;
  if (engine.getShake() > 0.0f) {
    int16_t amp = static_cast<int16_t>(engine.getShake() * 9.0f) + 1;
    shakeX = random(-amp, amp + 1);
    shakeY = random(-amp, amp + 1);
  }

  _tft.startWrite();
  for (int16_t bandY = 0; bandY < TANK_H; bandY += BAND_HEIGHT) {
    int16_t bandH = min<int16_t>(BAND_HEIGHT, TANK_H - bandY);
    renderBand(bandY, bandH, engine, cfg, status, pal, shakeX, shakeY);
#if PIN_TFT_BL < 0
    if (_currentBrightness < 98) {
      uint8_t scale = static_cast<uint8_t>((static_cast<uint16_t>(_currentBrightness) * 255) / 100);
      uint16_t* buf = _band->getBuffer();
      uint32_t count = static_cast<uint32_t>(TANK_W) * bandH;
      for (uint32_t i = 0; i < count; i++) {
        buf[i] = scale565(buf[i], scale);
      }
    }
#endif
    _tft.setAddrWindow(0, bandY, TANK_W, bandH);
    _tft.writePixels(_band->getBuffer(), static_cast<uint32_t>(TANK_W) * bandH, true, false);
  }
  _tft.endWrite();
}

void TankRenderer::renderBand(int16_t bandY, int16_t bandH, const TankEngine& engine,
                              const AppConfig& cfg, const LiveStatus& status,
                              const ThemePalette& pal, int16_t shakeX, int16_t shakeY) {
  WeatherKind weather = engine.activeWeather(cfg, status);

  if (cfg.scene == SceneId::WEATHER) {
    renderWeatherScene(bandY, bandH, engine, cfg, status, pal, weather);
    return;
  }
  if (cfg.scene == SceneId::FIREWORKS) {
    renderFireworksScene(bandY, bandH, engine, cfg, status, pal);
    return;
  }
  if (cfg.scene == SceneId::CLOCK) {
    renderClockScene(bandY, bandH, engine, cfg, status, pal, weather);
    return;
  }

  bool isNight = status.timeSynced && (status.hour >= 23 || status.hour < 6);
  float t = engine.getTime();

  drawBackground(bandY, bandH, engine, pal, weather, isNight);
  drawCrystalDecor(bandY, engine, pal, shakeX, shakeY);
  drawNeonFloor(bandY, engine, pal, shakeX, shakeY);
  drawKelp(bandY, engine, pal, shakeX, shakeY);

  // Ripples (water surface + knock shockwave)
  const Ripple* ripples = engine.getRipples();
  for (uint8_t i = 0; i < MAX_RIPPLES; i++) {
    if (!ripples[i].active) continue;
    int16_t rx = static_cast<int16_t>(ripples[i].x) + shakeX;
    int16_t ry = static_cast<int16_t>(ripples[i].y) - bandY + shakeY;
    int16_t r = static_cast<int16_t>(ripples[i].r);
    if (ripples[i].style == 1) {
      if (ry + r < 0 || ry - r >= bandH) continue;
      _band->drawCircle(rx, ry, r, pal.hud);
      if (r > 3) _band->drawCircle(rx, ry, r - 2, pal.accent);
    } else {
      if (ry + 3 < 0 || ry - 3 >= bandH) continue;
      _band->drawFastHLine(rx - r, ry, r * 2, pal.hud);
    }
  }

  // Rising bubbles
  const Bubble* bubbles = engine.getBubbles();
  for (uint8_t i = 0; i < MAX_BUBBLES; i++) {
    int16_t bx = static_cast<int16_t>(bubbles[i].x) + shakeX;
    int16_t by = static_cast<int16_t>(bubbles[i].y) - bandY + shakeY;
    int16_t br = bubbles[i].r;
    if (by + br < 0 || by - br >= bandH) continue;
    if (br <= 1) {
      _band->drawPixel(bx, by, pal.bubble);
    } else {
      _band->drawCircle(bx, by, br, pal.bubble);
      _band->drawPixel(bx - 1, by - 1, ST77XX_WHITE);
    }
  }

  // Food pellets
  const Pellet* pellets = engine.getPellets();
  for (uint8_t i = 0; i < MAX_PELLETS; i++) {
    if (!pellets[i].active) continue;
    int16_t px = static_cast<int16_t>(pellets[i].x) + shakeX;
    int16_t py = static_cast<int16_t>(pellets[i].y) - bandY + shakeY;
    if (py + 3 < 0 || py - 3 >= bandH) continue;
    uint16_t glow = ((static_cast<int>(t * 10) + i) & 1) ? pal.food : ST77XX_WHITE;
    _band->fillCircle(px, py, 2, pal.food);
    _band->drawPixel(px, py - 1, glow);
  }

  // Cyber fish
  const FishEntity* fish = engine.getFish();
  for (uint8_t i = 0; i < MAX_FISH; i++) {
    if (!fish[i].active) continue;
    drawFish(bandY, fish[i], pal, t, shakeX, shakeY);
  }

  // Particles
  const Particle* particles = engine.getParticles();
  for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
    if (!particles[i].active) continue;
    int16_t px = static_cast<int16_t>(particles[i].x) + shakeX;
    int16_t py = static_cast<int16_t>(particles[i].y) - bandY + shakeY;
    if (py < -2 || py >= bandH + 2) continue;
    uint16_t pc = (particles[i].colorType == 0) ? pal.food : (particles[i].colorType == 1 ? pal.accent : pal.hud);
    if (particles[i].life > particles[i].maxLife * 0.45f) {
      _band->fillRect(px, py, 2, 2, pc);
    } else {
      _band->drawPixel(px, py, pc);
    }
  }

  // Rain / Storm / Snow
  drawWeather(bandY, engine, pal, weather, shakeX, shakeY);

  // Subtle corner frame & optional HUD
  if (cfg.showHud) {
    drawHud(bandY, engine, cfg, status, pal, weather);
  }

  // Post FX: scanlines, lightning flash, glitch slicing
  uint8_t lightAlpha = static_cast<uint8_t>(constrain(engine.getLightning(), 0.0f, 1.0f) * 145.0f);
  applyPostFx(bandY, bandH, engine, cfg.glitchFx, lightAlpha);
}

void TankRenderer::drawBackground(int16_t bandY, int16_t bandH, const TankEngine& engine,
                                  const ThemePalette& pal, WeatherKind weather, bool isNight) {
  uint16_t* buf = _band->getBuffer();
  int16_t waterY = static_cast<int16_t>(engine.getWaterLine());
  float t = engine.getTime();

  uint8_t dim = isNight ? 185 : (weather == WeatherKind::CLOUDY ? 225 : 255);

  for (int16_t ly = 0; ly < bandH; ly++) {
    int16_t y = bandY + ly;
    uint16_t rowColor;
    if (y < waterY) {
      // Dark neon sky/glass hood above waterline
      uint8_t p = static_cast<uint8_t>((y * 255) / max<int16_t>(1, waterY));
      rowColor = blend565(ST77XX_BLACK, pal.topBg, 60 + (p >> 1));
    } else if (y < TANK_H / 2) {
      uint8_t p = static_cast<uint8_t>(((y - waterY) * 255) / max<int16_t>(1, TANK_H / 2 - waterY));
      rowColor = blend565(pal.topBg, pal.midBg, p);
    } else {
      uint8_t p = static_cast<uint8_t>(((y - TANK_H / 2) * 255) / max<int16_t>(1, TANK_H - TANK_H / 2));
      rowColor = blend565(pal.midBg, pal.botBg, p);
    }

    if (dim < 255) {
      rowColor = scale565(rowColor, dim);
    }
    // Subtle CRT scanline every 4th row
    if ((y & 3) == 0) {
      rowColor = scale565(rowColor, 224);
    }

    uint16_t* row = buf + ly * TANK_W;
    for (int16_t x = 0; x < TANK_W; x++) {
      row[x] = rowColor;
    }

    // Holographic caustic light shafts in upper half
    if (y > waterY && y < static_cast<int16_t>(engine.getFloorY()) - 10) {
      uint8_t shaftStrength = (weather == WeatherKind::CLEAR) ? 38 : 18;
      int16_t ray1 = static_cast<int16_t>(TANK_W * 0.25f + sinf(t * 0.7f) * 26.0f + (y - waterY) * 0.22f);
      int16_t ray2 = static_cast<int16_t>(TANK_W * 0.68f + cosf(t * 0.55f) * 22.0f - (y - waterY) * 0.14f);
      int16_t fade = max<int16_t>(0, shaftStrength - ((y - waterY) >> 2));
      if (fade > 0) {
        for (int16_t w = -9; w <= 9; w++) {
          int16_t xx1 = ray1 + w;
          if (xx1 >= 0 && xx1 < TANK_W) {
            row[xx1] = blend565(row[xx1], pal.gridHi, static_cast<uint8_t>(fade));
          }
          int16_t xx2 = ray2 + w;
          if (xx2 >= 0 && xx2 < TANK_W) {
            row[xx2] = blend565(row[xx2], pal.accent, static_cast<uint8_t>(fade >> 1));
          }
        }
      }
    }

    // Glowing wavy waterline
    if (y >= waterY - 1 && y <= waterY + 2) {
      for (int16_t x = 0; x < TANK_W; x++) {
        int16_t wave = static_cast<int16_t>(sinf(x * 0.08f + t * 2.6f) * 1.4f);
        if (y == waterY + wave) {
          row[x] = pal.hud;
        } else if (y == waterY + wave + 1) {
          row[x] = blend565(row[x], pal.gridHi, 110);
        }
      }
    }
  }
}

void TankRenderer::drawCrystalDecor(int16_t bandY, const TankEngine& engine,
                                    const ThemePalette& pal, int16_t sx, int16_t sy) {
  int16_t fy = static_cast<int16_t>(engine.getFloorY()) - bandY + sy;
  if (fy < -10 || fy > BAND_HEIGHT + 70) return;

  // Left cyber crystal pillar
  int16_t cx1 = static_cast<int16_t>(TANK_W * 0.16f) + sx;
  uint16_t darkC = scale565(pal.crystal, 90);
  uint16_t midC = scale565(pal.crystal, 165);
  _band->fillTriangle(cx1 - 8, fy + 2, cx1 + 8, fy + 2, cx1, fy - 42, darkC);
  _band->drawTriangle(cx1 - 8, fy + 2, cx1 + 8, fy + 2, cx1, fy - 42, pal.crystal);
  _band->fillTriangle(cx1 + 4, fy + 2, cx1 + 16, fy + 2, cx1 + 11, fy - 26, midC);
  _band->drawLine(cx1, fy - 42, cx1, fy + 2, pal.hud);

  // Right miniature city-reef monolith
  int16_t cx2 = static_cast<int16_t>(TANK_W * 0.80f) + sx;
  _band->fillRect(cx2 - 7, fy - 32, 14, 34, scale565(pal.grid, 110));
  _band->drawRect(cx2 - 7, fy - 32, 14, 34, pal.gridHi);
  // Glowing tiny cyber windows on monolith
  for (int16_t wy = 0; wy < 4; wy++) {
    uint16_t winC = ((static_cast<int>(engine.getTime() * 2.0f) + wy) % 3 == 0) ? pal.accent : pal.hud;
    _band->drawFastHLine(cx2 - 4, fy - 26 + wy * 6, 3, winC);
    _band->drawFastHLine(cx2 + 1, fy - 26 + wy * 6, 3, pal.gridHi);
  }
}

void TankRenderer::drawNeonFloor(int16_t bandY, const TankEngine& engine,
                                 const ThemePalette& pal, int16_t sx, int16_t sy) {
  int16_t fy = static_cast<int16_t>(engine.getFloorY()) + sy;
  if (fy > bandY + BAND_HEIGHT + 2) return;

  float t = engine.getTime();
  // Horizon glow line
  _band->drawFastHLine(0, fy - bandY, TANK_W, pal.gridHi);

  // Horizontal perspective lines
  int16_t bottom = TANK_H + sy;
  for (int16_t row = 1; row <= 5; row++) {
    float p = (static_cast<float>(row) / 5.0f);
    int16_t gy = fy + static_cast<int16_t>(p * p * (bottom - fy));
    if (gy >= bandY - 1 && gy <= bandY + BAND_HEIGHT) {
      _band->drawFastHLine(0, gy - bandY, TANK_W, (row == 1) ? pal.gridHi : pal.grid);
    }
  }

  // Perspective radial lines drifting slightly for holographic depth
  int16_t vanishX = TANK_W / 2 + static_cast<int16_t>(sinf(t * 0.45f) * 14.0f) + sx;
  int16_t vanishY = fy - 26;
  for (int16_t i = -5; i <= 5; i++) {
    int16_t bx = vanishX + i * 38;
    int16_t tx = vanishX + i * 16;
    _band->drawLine(tx, fy - bandY, bx, bottom - bandY, (i == 0) ? pal.gridHi : pal.grid);
  }
  (void)vanishY;
}

void TankRenderer::drawKelp(int16_t bandY, const TankEngine& engine,
                            const ThemePalette& pal, int16_t sx, int16_t sy) {
  const Kelp* kelps = engine.getKelp();
  float t = engine.getTime();
  int16_t baseY = static_cast<int16_t>(engine.getFloorY()) + 2 + sy;

  for (uint8_t i = 0; i < MAX_KELP; i++) {
    const Kelp& k = kelps[i];
    uint16_t col = k.altColor ? pal.kelpB : pal.kelpA;
    uint16_t tipCol = blend565(col, ST77XX_WHITE, 120);

    float px = k.x + sx;
    float py = baseY;
    for (uint8_t s = 1; s <= k.segments; s++) {
      float sway = sinf(t * 1.9f + k.phase + s * 0.55f) * (s * 1.45f);
      float nx = k.x + sway + sx;
      float ny = baseY - s * k.segLen;
      _band->drawLine(static_cast<int16_t>(px), static_cast<int16_t>(py) - bandY,
                      static_cast<int16_t>(nx), static_cast<int16_t>(ny) - bandY,
                      (s == k.segments) ? tipCol : col);
      if (s > 1 && (s % 2 == 0)) {
        int16_t lx = static_cast<int16_t>(nx) + ((i & 1) ? 4 : -4);
        int16_t ly = static_cast<int16_t>(ny) - bandY - 2;
        _band->drawLine(static_cast<int16_t>(nx), static_cast<int16_t>(ny) - bandY, lx, ly, col);
      }
      px = nx;
      py = ny;
    }
  }
}

void TankRenderer::drawFish(int16_t bandY, const FishEntity& f, const ThemePalette& pal,
                            float t, int16_t sx, int16_t sy) {
  int16_t cyCheck = static_cast<int16_t>(f.y) - bandY + sy;
  // Generous vertical band reject covering tall angel/shark fins and pitched dives
  if (cyCheck < -42 || cyCheck > BAND_HEIGHT + 42) return;

  float sz = f.size;
  float ts = f.turnScale;
  float cp = cosf(f.pitch);
  float sp = sinf((ts >= 0.0f) ? f.pitch : -f.pitch);
  float ox = f.x + sx;
  float oy = f.y - bandY + sy;

  auto tx = [&](float lx, float ly) -> int16_t {
    float x0 = lx * ts * sz;
    float y0 = ly * sz;
    return static_cast<int16_t>(roundf(ox + x0 * cp - y0 * sp));
  };
  auto ty = [&](float lx, float ly) -> int16_t {
    float x0 = lx * ts * sz;
    float y0 = ly * sz;
    return static_cast<int16_t>(roundf(oy + x0 * sp + y0 * cp));
  };
  auto fillQuad = [&](int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                      int16_t x2, int16_t y2, int16_t x3, int16_t y3, uint16_t col) {
    _band->fillTriangle(x0, y0, x1, y1, x2, y2, col);
    _band->fillTriangle(x0, y0, x2, y2, x3, y3, col);
  };

  // Atmospheric depth dimming (farther fish blend subtly into water)
  uint8_t fogMix = static_cast<uint8_t>(constrain((1.0f - f.depth) * 280.0f, 0.0f, 95.0f));
  uint16_t baseBody = blend565(pal.fishColors[f.colorIdx], pal.midBg, fogMix);
  uint16_t baseAcc  = blend565(pal.fishAccents[f.colorIdx], pal.midBg, fogMix >> 1);
  if (f.eatFlash > 0.1f) {
    baseBody = blend565(baseBody, ST77XX_WHITE, static_cast<uint8_t>(f.eatFlash * 170));
  }

  uint16_t dorsalCol = blend565(baseBody, ST77XX_WHITE, 82);
  uint16_t bellyCol  = blend565(baseBody, pal.botBg, 92);
  uint16_t finCol    = blend565(baseAcc, pal.midBg, 108);
  uint16_t finRayCol = blend565(baseAcc, ST77XX_WHITE, 85);
  uint16_t gillCol   = scale565(baseBody, 118);

  // Subtle breathing gill & rowing pectoral fin motion
  float finRow = sinf(f.finPhase);
  float gillBreath = sinf(f.gillPhase) * 0.65f;

  // Spine helper: traveling S-curve growing toward the caudal fin
  auto wave = [&](float s, float amp) -> float {
    return sinf(f.phase - s * 1.15f) * amp;
  };

  if (f.species == FishSpecies::TETRA) {
    // Sleek streamlined neon tetra with iridescent lateral band & forked tail
    const float sxPos[6]  = { 11.5f, 7.0f, 2.0f, -3.5f, -8.5f, -12.5f };
    const float halfH[6]  = {  1.0f, 3.6f, 4.9f,  4.1f,  2.2f,   1.3f };
    const float wAmp[6]   = {  0.0f, 0.25f, 0.65f, 1.25f, 2.0f,  2.9f };
    float syOff[6];
    for (int i = 0; i < 6; i++) syOff[i] = wave(i * 0.85f, wAmp[i]);

    // Tail fin (forked translucent rays)
    float tailW = wave(5.4f, 4.6f);
    int16_t trX = tx(sxPos[5], syOff[5]), trY = ty(sxPos[5], syOff[5]);
    int16_t tuX = tx(-19.5f, tailW - 5.2f), tuY = ty(-19.5f, tailW - 5.2f);
    int16_t tmX = tx(-15.5f, tailW * 0.8f), tmY = ty(-15.5f, tailW * 0.8f);
    int16_t tlX = tx(-19.5f, tailW + 5.2f), tlY = ty(-19.5f, tailW + 5.2f);
    _band->fillTriangle(trX, trY - 1, tuX, tuY, tmX, tmY, finCol);
    _band->fillTriangle(trX, trY + 1, tlX, tlY, tmX, tmY, finCol);
    _band->drawLine(trX, trY, tuX, tuY, finRayCol);
    _band->drawLine(trX, trY, tlX, tlY, finRayCol);

    // Dorsal & anal fins
    _band->fillTriangle(tx(2.0f, syOff[2] - 4.5f), ty(2.0f, syOff[2] - 4.5f),
                        tx(-3.8f, syOff[3] - 8.4f), ty(-3.8f, syOff[3] - 8.4f),
                        tx(-4.5f, syOff[3] - 3.2f), ty(-4.5f, syOff[3] - 3.2f), finCol);
    _band->drawLine(tx(1.5f, syOff[2] - 4.5f), ty(1.5f, syOff[2] - 4.5f),
                    tx(-3.8f, syOff[3] - 8.4f), ty(-3.8f, syOff[3] - 8.4f), finRayCol);
    _band->fillTriangle(tx(-2.5f, syOff[3] + 3.6f), ty(-2.5f, syOff[3] + 3.6f),
                        tx(-7.5f, syOff[4] + 5.8f), ty(-7.5f, syOff[4] + 5.8f),
                        tx(-8.0f, syOff[4] + 2.0f), ty(-8.0f, syOff[4] + 2.0f), finCol);

    // Segmented counter-shaded hull (top lit half + lower belly half)
    for (int i = 0; i < 5; i++) {
      int16_t d0x = tx(sxPos[i], syOff[i] - halfH[i]), d0y = ty(sxPos[i], syOff[i] - halfH[i]);
      int16_t d1x = tx(sxPos[i + 1], syOff[i + 1] - halfH[i + 1]), d1y = ty(sxPos[i + 1], syOff[i + 1] - halfH[i + 1]);
      int16_t m0x = tx(sxPos[i], syOff[i] + halfH[i] * 0.1f), m0y = ty(sxPos[i], syOff[i] + halfH[i] * 0.1f);
      int16_t m1x = tx(sxPos[i + 1], syOff[i + 1] + halfH[i + 1] * 0.1f), m1y = ty(sxPos[i + 1], syOff[i + 1] + halfH[i + 1] * 0.1f);
      int16_t b0x = tx(sxPos[i], syOff[i] + halfH[i]), b0y = ty(sxPos[i], syOff[i] + halfH[i]);
      int16_t b1x = tx(sxPos[i + 1], syOff[i + 1] + halfH[i + 1]), b1y = ty(sxPos[i + 1], syOff[i + 1] + halfH[i + 1]);
      fillQuad(d0x, d0y, d1x, d1y, m1x, m1y, m0x, m0y, (i < 2) ? dorsalCol : baseBody);
      fillQuad(m0x, m0y, m1x, m1y, b1x, b1y, b0x, b0y, bellyCol);
    }

    // Iridescent neon lateral stripe
    for (int i = 0; i < 4; i++) {
      _band->drawLine(tx(sxPos[i] - 0.5f, syOff[i]), ty(sxPos[i] - 0.5f, syOff[i]),
                      tx(sxPos[i + 1], syOff[i + 1]), ty(sxPos[i + 1], syOff[i + 1]),
                      (i < 2) ? baseAcc : finRayCol);
    }
    // Reddish-pink/accent lower tail splash classic of neon tetra
    _band->drawLine(tx(-2.5f, syOff[3] + 1.6f), ty(-2.5f, syOff[3] + 1.6f),
                    tx(-10.5f, syOff[4] + 1.1f), ty(-10.5f, syOff[4] + 1.1f), pal.accent);

    // Rowing pectoral fin + gill slit
    _band->fillTriangle(tx(5.2f, 1.0f), ty(5.2f, 1.0f),
                        tx(0.8f, 3.8f + finRow * 1.9f), ty(0.8f, 3.8f + finRow * 1.9f),
                        tx(3.5f, 3.2f), ty(3.5f, 3.2f), finRayCol);
    _band->drawLine(tx(6.0f + gillBreath, -1.6f), ty(6.0f + gillBreath, -1.6f),
                    tx(5.4f + gillBreath, 1.8f), ty(5.4f + gillBreath, 1.8f), gillCol);

    // Layered realistic eye
    int16_t ex = tx(8.0f, -0.9f), ey = ty(8.0f, -0.9f);
    _band->fillCircle(ex, ey, 2, ST77XX_BLACK);
    _band->drawPixel(ex, ey, baseAcc);
    _band->drawPixel(ex + (ts >= 0 ? 1 : -1), ey - 1, ST77XX_WHITE);

  } else if (f.species == FishSpecies::KOI) {
    // Graceful articulated cyber koi with flowing veil tail, calico patches, barbels & glossy back
    const float sxPos[6]  = { 14.0f, 9.0f, 3.0f, -3.5f, -9.5f, -14.0f };
    const float halfH[6]  = {  1.6f, 5.1f, 6.4f,  5.3f,  3.1f,   1.7f };
    const float wAmp[6]   = {  0.0f, 0.25f, 0.7f, 1.45f, 2.5f,   3.6f };
    float syOff[6];
    for (int i = 0; i < 6; i++) syOff[i] = wave(i * 0.90f, wAmp[i]);

    // Flowing veil caudal tail with soft internal rays
    float tW1 = wave(5.5f, 5.2f);
    float tW2 = wave(6.6f, 6.8f);
    int16_t trX = tx(sxPos[5], syOff[5]), trY = ty(sxPos[5], syOff[5]);
    int16_t tuX = tx(-24.5f, tW2 - 6.8f), tuY = ty(-24.5f, tW2 - 6.8f);
    int16_t tmX = tx(-19.5f, tW1 * 0.9f), tmY = ty(-19.5f, tW1 * 0.9f);
    int16_t tlX = tx(-24.5f, tW2 + 6.8f), tlY = ty(-24.5f, tW2 + 6.8f);
    _band->fillTriangle(trX, trY - 1, tuX, tuY, tmX, tmY, finCol);
    _band->fillTriangle(trX, trY + 1, tlX, tlY, tmX, tmY, finCol);
    _band->drawLine(trX, trY, tuX, tuY, ST77XX_WHITE);
    _band->drawLine(trX, trY, tx(-22.0f, tW2 - 2.6f), ty(-22.0f, tW2 - 2.6f), finRayCol);
    _band->drawLine(trX, trY, tx(-22.0f, tW2 + 2.6f), ty(-22.0f, tW2 + 2.6f), finRayCol);
    _band->drawLine(trX, trY, tlX, tlY, ST77XX_WHITE);

    // Sweeping dorsal fin along spine
    int16_t df0x = tx(3.8f, syOff[2] - 5.8f), df0y = ty(3.8f, syOff[2] - 5.8f);
    int16_t df1x = tx(-1.0f, syOff[2] - 9.6f), df1y = ty(-1.0f, syOff[2] - 9.6f);
    int16_t df2x = tx(-7.8f, syOff[4] - 7.8f), df2y = ty(-7.8f, syOff[4] - 7.8f);
    int16_t df3x = tx(-7.2f, syOff[4] - 3.4f), df3y = ty(-7.2f, syOff[4] - 3.4f);
    fillQuad(df0x, df0y, df1x, df1y, df2x, df2y, df3x, df3y, finCol);
    _band->drawLine(df0x, df0y, df1x, df1y, ST77XX_WHITE);
    _band->drawLine(df1x, df1y, df2x, df2y, finRayCol);

    // Rounded counter-shaded body hull (pearl-white lower belly like real Nishikigoi!)
    uint16_t koiBelly = blend565(ST77XX_WHITE, baseBody, 95);
    for (int i = 0; i < 5; i++) {
      int16_t d0x = tx(sxPos[i], syOff[i] - halfH[i]), d0y = ty(sxPos[i], syOff[i] - halfH[i]);
      int16_t d1x = tx(sxPos[i + 1], syOff[i + 1] - halfH[i + 1]), d1y = ty(sxPos[i + 1], syOff[i + 1] - halfH[i + 1]);
      int16_t m0x = tx(sxPos[i], syOff[i] + halfH[i] * 0.2f), m0y = ty(sxPos[i], syOff[i] + halfH[i] * 0.2f);
      int16_t m1x = tx(sxPos[i + 1], syOff[i + 1] + halfH[i + 1] * 0.2f), m1y = ty(sxPos[i + 1], syOff[i + 1] + halfH[i + 1] * 0.2f);
      int16_t b0x = tx(sxPos[i], syOff[i] + halfH[i]), b0y = ty(sxPos[i], syOff[i] + halfH[i]);
      int16_t b1x = tx(sxPos[i + 1], syOff[i + 1] + halfH[i + 1]), b1y = ty(sxPos[i + 1], syOff[i + 1] + halfH[i + 1]);
      fillQuad(d0x, d0y, d1x, d1y, m1x, m1y, m0x, m0y, (i < 3) ? baseBody : dorsalCol);
      fillQuad(m0x, m0y, m1x, m1y, b1x, b1y, b0x, b0y, koiBelly);
      // Specular dorsal water-light ridge
      if (i < 4) {
        _band->drawLine(d0x, d0y, d1x, d1y, dorsalCol);
      }
    }

    // Organic calico koi markings
    _band->fillCircle(tx(5.0f, syOff[1] - 1.5f), ty(5.0f, syOff[1] - 1.5f), max<int16_t>(2, static_cast<int16_t>(2.8f * sz)), ST77XX_WHITE);
    _band->fillCircle(tx(-1.2f, syOff[2] - 0.8f), ty(-1.2f, syOff[2] - 0.8f), max<int16_t>(2, static_cast<int16_t>(2.5f * sz)), baseAcc);
    _band->fillCircle(tx(-6.8f, syOff[3] + 0.6f), ty(-6.8f, syOff[3] + 0.6f), max<int16_t>(1, static_cast<int16_t>(2.0f * sz)), ST77XX_BLACK);

    // Subtle koi barbels (whiskers) near mouth
    _band->drawLine(tx(13.4f, 0.8f), ty(13.4f, 0.8f),
                    tx(16.6f, 2.8f + finRow * 0.6f), ty(16.6f, 2.8f + finRow * 0.6f), baseAcc);

    // Flowing translucent fan pectoral fin + animated gill curve
    _band->fillTriangle(tx(6.2f, 2.0f), ty(6.2f, 2.0f),
                        tx(-1.2f, 8.6f + finRow * 2.5f), ty(-1.2f, 8.6f + finRow * 2.5f),
                        tx(3.8f, 6.2f + finRow * 1.4f), ty(3.8f, 6.2f + finRow * 1.4f), finCol);
    _band->drawLine(tx(6.2f, 2.0f), ty(6.2f, 2.0f),
                    tx(-1.2f, 8.6f + finRow * 2.5f), ty(-1.2f, 8.6f + finRow * 2.5f), ST77XX_WHITE);
    _band->drawLine(tx(7.2f + gillBreath, -2.5f), ty(7.2f + gillBreath, -2.5f),
                    tx(6.2f + gillBreath, 2.5f), ty(6.2f + gillBreath, 2.5f), gillCol);

    // Layered eye with bright cornea glint
    int16_t ex = tx(9.8f, -1.5f), ey = ty(9.8f, -1.5f);
    _band->fillCircle(ex, ey, 2, baseAcc);
    _band->fillCircle(ex, ey, 1, ST77XX_BLACK);
    _band->drawPixel(ex + (ts >= 0 ? 1 : -1), ey - 1, ST77XX_WHITE);

  } else if (f.species == FishSpecies::ANGEL) {
    // Graceful holographic angelfish with sweeping trailing dorsal/anal filaments
    float tw = wave(4.2f, 3.8f);
    float finLag = sinf(f.phase - 1.6f) * 2.6f;

    // Trailing long dorsal & anal ribbon sails
    int16_t dTipX = tx(-11.0f, -18.5f + finLag), dTipY = ty(-11.0f, -18.5f + finLag);
    int16_t aTipX = tx(-11.5f,  18.5f - finLag), aTipY = ty(-11.5f,  18.5f - finLag);
    _band->fillTriangle(tx(5.0f, -3.5f), ty(5.0f, -3.5f),
                        dTipX, dTipY,
                        tx(-4.2f, -4.5f), ty(-4.2f, -4.5f), finCol);
    _band->fillTriangle(tx(4.2f, 3.5f), ty(4.2f, 3.5f),
                        aTipX, aTipY,
                        tx(-4.2f, 4.5f), ty(-4.2f, 4.5f), finCol);
    _band->drawLine(tx(5.0f, -3.5f), ty(5.0f, -3.5f), dTipX, dTipY, finRayCol);
    _band->drawLine(tx(4.2f, 3.5f), ty(4.2f, 3.5f), aTipX, aTipY, finRayCol);

    // Delicate trailing pelvic feelers
    _band->drawLine(tx(3.6f, 5.2f), ty(3.6f, 5.2f),
                    tx(-3.5f, 15.5f + finRow * 2.2f), ty(-3.5f, 15.5f + finRow * 2.2f), ST77XX_WHITE);

    // Flowing fan caudal tail
    _band->fillTriangle(tx(-6.0f, tw * 0.35f), ty(-6.0f, tw * 0.35f),
                        tx(-16.5f, tw - 6.0f), ty(-16.5f, tw - 6.0f),
                        tx(-16.5f, tw + 6.0f), ty(-16.5f, tw + 6.0f), finCol);
    _band->drawLine(tx(-6.0f, tw * 0.35f), ty(-6.0f, tw * 0.35f),
                    tx(-16.5f, tw - 6.0f), ty(-16.5f, tw - 6.0f), finRayCol);
    _band->drawLine(tx(-6.0f, tw * 0.35f), ty(-6.0f, tw * 0.35f),
                    tx(-16.5f, tw + 6.0f), ty(-16.5f, tw + 6.0f), finRayCol);

    // Sculpted tall diamond disc body with counter-shading
    _band->fillTriangle(tx(10.0f, 0.0f), ty(10.0f, 0.0f),
                        tx(0.5f, -9.2f), ty(0.5f, -9.2f),
                        tx(-7.0f, 0.0f), ty(-7.0f, 0.0f), dorsalCol);
    _band->fillTriangle(tx(10.0f, 0.0f), ty(10.0f, 0.0f),
                        tx(0.5f, 9.2f), ty(0.5f, 9.2f),
                        tx(-7.0f, 0.0f), ty(-7.0f, 0.0f), bellyCol);
    _band->fillTriangle(tx(7.0f, 0.0f), ty(7.0f, 0.0f),
                        tx(0.0f, -6.2f), ty(0.0f, -6.2f),
                        tx(-5.2f, 0.0f), ty(-5.2f, 0.0f), baseBody);

    // Vertical cyber-angelfish zebra bars
    uint16_t barCol = blend565(baseAcc, ST77XX_BLACK, 110);
    _band->drawLine(tx(3.8f, -4.5f), ty(3.8f, -4.5f), tx(3.2f, 4.5f), ty(3.2f, 4.5f), barCol);
    _band->drawLine(tx(-0.5f, -7.8f), ty(-0.5f, -7.8f), tx(-1.2f, 7.8f), ty(-1.2f, 7.8f), baseAcc);
    _band->drawLine(tx(-4.2f, -4.8f), ty(-4.2f, -4.8f), tx(-4.8f, 4.8f), ty(-4.8f, 4.8f), barCol);

    // Layered eye
    int16_t ex = tx(5.5f, -1.3f), ey = ty(5.5f, -1.3f);
    _band->fillCircle(ex, ey, 2, ST77XX_BLACK);
    _band->drawPixel(ex, ey, baseAcc);
    _band->drawPixel(ex + (ts >= 0 ? 1 : -1), ey - 1, ST77XX_WHITE);

  } else if (f.species == FishSpecies::SHARK) {
    // Sleek apex Cyber Shark with overhang snout, tall dorsal, heterocercal tail, 5 gill slits & teeth
    const float sxPos[6]    = { 21.0f, 13.0f, 4.5f, -5.0f, -14.0f, -21.0f };
    const float dorsalH[6]  = {  0.8f,  4.4f, 6.2f,  5.2f,   3.0f,   1.5f };
    const float ventralH[6] = {  0.4f,  3.8f, 5.2f,  4.4f,   2.3f,   1.4f };
    const float wAmp[6]     = {  0.0f,  0.25f, 0.75f, 1.55f, 2.7f,   3.9f };
    float syOff[6];
    for (int i = 0; i < 6; i++) syOff[i] = wave(i * 0.88f, wAmp[i]);

    // Theme-matched steel-cyber shark colors
    uint16_t sharkBack  = blend565(rgb565(56, 72, 94), pal.hud, 45);
    uint16_t sharkMid   = blend565(rgb565(92, 114, 138), pal.midBg, 35);
    uint16_t sharkBelly = blend565(ST77XX_WHITE, pal.midBg, 52);
    uint16_t sharkFin   = blend565(sharkBack, pal.hud, 55);
    uint16_t neonTrim   = (f.state == FishState::SEEK || f.eatFlash > 0.1f) ? pal.accent : pal.hud;
    if (f.eatFlash > 0.1f) {
      sharkBack = blend565(sharkBack, ST77XX_WHITE, static_cast<uint8_t>(f.eatFlash * 110));
    }

    // Iconic asymmetric heterocercal caudal fin (longer sweeping upper lobe!)
    float tW = wave(5.8f, 6.2f);
    int16_t trX = tx(sxPos[5], syOff[5]), trY = ty(sxPos[5], syOff[5]);
    int16_t tuX = tx(-33.5f, tW - 11.8f), tuY = ty(-33.5f, tW - 11.8f);
    int16_t tmX = tx(-24.8f, tW * 0.85f), tmY = ty(-24.8f, tW * 0.85f);
    int16_t tlX = tx(-28.8f, tW + 7.2f),  tlY = ty(-28.8f, tW + 7.2f);
    _band->fillTriangle(trX, trY - 1, tuX, tuY, tmX, tmY, sharkFin);
    _band->fillTriangle(trX, trY + 1, tlX, tlY, tmX, tmY, sharkBack);
    _band->drawLine(trX, trY - 1, tuX, tuY, neonTrim);
    _band->drawLine(trX, trY + 1, tlX, tlY, sharkMid);

    // Rear pelvic, anal & second dorsal mini-fins
    _band->fillTriangle(tx(-10.5f, syOff[4] - 3.0f), ty(-10.5f, syOff[4] - 3.0f),
                        tx(-14.8f, syOff[4] - 6.8f), ty(-14.8f, syOff[4] - 6.8f),
                        tx(-15.5f, syOff[4] - 2.4f), ty(-15.5f, syOff[4] - 2.4f), sharkFin);
    _band->fillTriangle(tx(-11.0f, syOff[4] + 2.4f), ty(-11.0f, syOff[4] + 2.4f),
                        tx(-14.8f, syOff[4] + 5.2f), ty(-14.8f, syOff[4] + 5.2f),
                        tx(-15.2f, syOff[4] + 1.8f), ty(-15.2f, syOff[4] + 1.8f), sharkBack);
    _band->fillTriangle(tx(-2.8f, syOff[3] + 4.4f), ty(-2.8f, syOff[3] + 4.4f),
                        tx(-7.8f, syOff[3] + 7.8f), ty(-7.8f, syOff[3] + 7.8f),
                        tx(-7.5f, syOff[3] + 3.4f), ty(-7.5f, syOff[3] + 3.4f), sharkMid);

    // Iconic tall swept-back first dorsal fin
    int16_t df0x = tx(5.5f, syOff[2] - 5.6f),  df0y = ty(5.5f, syOff[2] - 5.6f);
    int16_t df1x = tx(-4.2f, syOff[2] - 15.8f), df1y = ty(-4.2f, syOff[2] - 15.8f);
    int16_t df2x = tx(-3.2f, syOff[3] - 4.8f),  df2y = ty(-3.2f, syOff[3] - 4.8f);
    _band->fillTriangle(df0x, df0y, df1x, df1y, df2x, df2y, sharkFin);
    _band->drawLine(df0x, df0y, df1x, df1y, neonTrim);

    // Torpedo counter-shaded hull (sleek steel dorsal + bright silver-white belly)
    for (int i = 0; i < 5; i++) {
      int16_t d0x = tx(sxPos[i], syOff[i] - dorsalH[i]), d0y = ty(sxPos[i], syOff[i] - dorsalH[i]);
      int16_t d1x = tx(sxPos[i + 1], syOff[i + 1] - dorsalH[i + 1]), d1y = ty(sxPos[i + 1], syOff[i + 1] - dorsalH[i + 1]);
      int16_t m0x = tx(sxPos[i], syOff[i] + ventralH[i] * 0.25f), m0y = ty(sxPos[i], syOff[i] + ventralH[i] * 0.25f);
      int16_t m1x = tx(sxPos[i + 1], syOff[i + 1] + ventralH[i + 1] * 0.25f), m1y = ty(sxPos[i + 1], syOff[i + 1] + ventralH[i + 1] * 0.25f);
      int16_t b0x = tx(sxPos[i], syOff[i] + ventralH[i]), b0y = ty(sxPos[i], syOff[i] + ventralH[i]);
      int16_t b1x = tx(sxPos[i + 1], syOff[i + 1] + ventralH[i + 1]), b1y = ty(sxPos[i + 1], syOff[i + 1] + ventralH[i + 1]);
      fillQuad(d0x, d0y, d1x, d1y, m1x, m1y, m0x, m0y, (i < 2) ? sharkBack : sharkMid);
      fillQuad(m0x, m0y, m1x, m1y, b1x, b1y, b0x, b0y, sharkBelly);
      // Overhead water-light ridge & subtle cyber lateral seam
      _band->drawLine(d0x, d0y, d1x, d1y, (i == 0) ? neonTrim : blend565(sharkBack, ST77XX_WHITE, 70));
      if (i < 4) {
        _band->drawLine(m0x, m0y, m1x, m1y, blend565(sharkMid, neonTrim, 95));
      }
    }

    // Long swept pectoral hydrofoil fin
    float pFlex = finRow * 1.6f;
    int16_t pf0x = tx(6.8f, 3.0f), pf0y = ty(6.8f, 3.0f);
    int16_t pf1x = tx(-2.5f, 12.2f + pFlex), pf1y = ty(-2.5f, 12.2f + pFlex);
    int16_t pf2x = tx(0.8f, 3.8f), pf2y = ty(0.8f, 3.8f);
    _band->fillTriangle(pf0x, pf0y, pf1x, pf1y, pf2x, pf2y, sharkBack);
    _band->drawLine(pf0x, pf0y, pf1x, pf1y, neonTrim);

    // 5 crisp dark breathing gill slits
    for (int g = 0; g < 5; g++) {
      float gx = 8.4f - g * 1.45f + gillBreath * 0.45f;
      _band->drawLine(tx(gx, -0.6f), ty(gx, -0.6f),
                      tx(gx - 0.5f, 2.5f), ty(gx - 0.5f, 2.5f), ST77XX_BLACK);
    }

    // Menacing underslung jaw with tiny white teeth glint (opens wider when biting!)
    float jawOpen = (f.eatFlash > 0.1f) ? 2.6f : (f.state == FishState::SEEK ? 1.5f : 0.4f);
    int16_t m0x = tx(16.8f, 1.4f), m0y = ty(16.8f, 1.4f);
    int16_t m1x = tx(10.8f, 2.6f + jawOpen * 0.5f), m1y = ty(10.8f, 2.6f + jawOpen * 0.5f);
    int16_t m2x = tx(15.2f, 2.4f + jawOpen), m2y = ty(15.2f, 2.4f + jawOpen);
    _band->fillTriangle(m0x, m0y, m1x, m1y, m2x, m2y, ST77XX_BLACK);
    _band->drawPixel(tx(15.2f, 1.7f), ty(15.2f, 1.7f), ST77XX_WHITE);
    _band->drawPixel(tx(13.6f, 2.0f), ty(13.6f, 2.0f), ST77XX_WHITE);
    if (jawOpen > 1.0f) {
      _band->drawPixel(tx(14.4f, 2.5f + jawOpen * 0.6f), ty(14.4f, 2.5f + jawOpen * 0.6f), ST77XX_WHITE);
    }

    // Cold predatory eye with subtle neon glint
    int16_t ex = tx(14.2f, -1.6f), ey = ty(14.2f, -1.6f);
    _band->fillCircle(ex, ey, 2, ST77XX_BLACK);
    _band->drawPixel(ex, ey, neonTrim);
    _band->drawPixel(ex + (ts >= 0 ? 1 : -1), ey - 1, ST77XX_WHITE);

  } else {
    // Articulated multi-plate cyber dronefish with hinged chassis & glowing energy core
    float w1 = wave(1.6f, 1.3f);
    float w2 = wave(3.2f, 2.7f);
    float w3 = wave(4.8f, 4.2f);
    uint16_t plateDark = scale565(baseBody, 95);
    uint16_t plateMid  = scale565(baseBody, 155);
    uint16_t thrustCol = ((static_cast<int>(t * 18.0f) & 1) == 0) ? baseAcc : ST77XX_WHITE;

    // Articulated ion-thruster tail fin
    _band->fillTriangle(tx(-10.2f, w2), ty(-10.2f, w2),
                        tx(-19.5f, w3 - 5.2f), ty(-19.5f, w3 - 5.2f),
                        tx(-17.0f, w3), ty(-17.0f, w3), thrustCol);
    _band->fillTriangle(tx(-10.2f, w2), ty(-10.2f, w2),
                        tx(-19.5f, w3 + 5.2f), ty(-19.5f, w3 + 5.2f),
                        tx(-17.0f, w3), ty(-17.0f, w3), finCol);

    // Rear hinged tail-chassis plate
    fillQuad(tx(-4.2f, w1 - 3.6f), ty(-4.2f, w1 - 3.6f),
             tx(-10.5f, w2 - 2.0f), ty(-10.5f, w2 - 2.0f),
             tx(-10.5f, w2 + 2.0f), ty(-10.5f, w2 + 2.0f),
             tx(-4.2f, w1 + 3.6f), ty(-4.2f, w1 + 3.6f), plateDark);
    _band->drawLine(tx(-4.2f, w1 - 3.6f), ty(-4.2f, w1 - 3.6f),
                    tx(-10.5f, w2 - 2.0f), ty(-10.5f, w2 - 2.0f), baseBody);
    _band->drawLine(tx(-4.2f, w1 + 3.6f), ty(-4.2f, w1 + 3.6f),
                    tx(-10.5f, w2 + 2.0f), ty(-10.5f, w2 + 2.0f), baseBody);

    // Mid hinged chassis segment + stabilizer dorsal fin
    _band->fillTriangle(tx(2.2f, -5.0f), ty(2.2f, -5.0f),
                        tx(-3.2f, w1 - 8.2f), ty(-3.2f, w1 - 8.2f),
                        tx(-4.2f, w1 - 3.5f), ty(-4.2f, w1 - 3.5f), finCol);
    fillQuad(tx(3.5f, -4.8f), ty(3.5f, -4.8f),
             tx(-4.5f, w1 - 3.8f), ty(-4.5f, w1 - 3.8f),
             tx(-4.5f, w1 + 3.8f), ty(-4.5f, w1 + 3.8f),
             tx(3.5f, 4.8f), ty(3.5f, 4.8f), plateMid);
    // Glowing power core line
    _band->drawLine(tx(2.2f, 0.0f), ty(2.2f, 0.0f), tx(-3.8f, w1), ty(-3.8f, w1), baseAcc);
    _band->drawLine(tx(3.5f, -4.8f), ty(3.5f, -4.8f), tx(-4.5f, w1 - 3.8f), ty(-4.5f, w1 - 3.8f), dorsalCol);

    // Armored nose cone / head unit
    fillQuad(tx(11.8f, -1.2f), ty(11.8f, -1.2f),
             tx(3.2f, -5.0f), ty(3.2f, -5.0f),
             tx(3.2f, 5.0f), ty(3.2f, 5.0f),
             tx(11.8f, 1.5f), ty(11.8f, 1.5f), plateDark);
    _band->drawLine(tx(11.8f, -1.2f), ty(11.8f, -1.2f), tx(3.2f, -5.0f), ty(3.2f, -5.0f), dorsalCol);
    _band->drawLine(tx(11.8f, 1.5f), ty(11.8f, 1.5f), tx(3.2f, 5.0f), ty(3.2f, 5.0f), baseBody);

    // Glowing optical visor eye + antenna beacon
    _band->drawLine(tx(9.2f, -1.4f), ty(9.2f, -1.4f), tx(5.5f, -1.8f), ty(5.5f, -1.8f), baseAcc);
    _band->drawPixel(tx(9.2f, -1.4f), ty(9.2f, -1.4f), ST77XX_WHITE);
    _band->drawLine(tx(4.2f, -4.8f), ty(4.2f, -4.8f), tx(2.5f, -8.2f), ty(2.5f, -8.2f), baseBody);
    _band->drawPixel(tx(2.5f, -8.2f), ty(2.5f, -8.2f), thrustCol);
    // Gill exhaust vents
    _band->drawLine(tx(2.8f + gillBreath, -1.8f), ty(2.8f + gillBreath, -1.8f),
                    tx(2.2f + gillBreath, 1.8f), ty(2.2f + gillBreath, 1.8f), gillCol);
  }
}

void TankRenderer::drawWeather(int16_t bandY, const TankEngine& engine,
                               const ThemePalette& pal, WeatherKind weather, int16_t sx, int16_t sy) {
  uint8_t activeDrops = (weather == WeatherKind::STORM) ? MAX_RAIN
                      : (weather == WeatherKind::RAIN ? 18
                      : (weather == WeatherKind::SNOW ? 16 : 0));
  if (activeDrops == 0) return;

  const RainDrop* rain = engine.getRain();
  for (uint8_t i = 0; i < activeDrops; i++) {
    int16_t x = static_cast<int16_t>(rain[i].x) + sx;
    int16_t y = static_cast<int16_t>(rain[i].y) - bandY + sy;
    if (y + rain[i].len < 0 || y >= BAND_HEIGHT + 4) continue;
    if (weather == WeatherKind::SNOW) {
      _band->fillRect(x, y, 2, 2, ST77XX_WHITE);
    } else {
      _band->drawLine(x, y, x - 2, y + rain[i].len, (weather == WeatherKind::STORM && (i % 3 == 0)) ? ST77XX_WHITE : pal.rain);
    }
  }
}

void TankRenderer::drawHud(int16_t bandY, const TankEngine& engine, const AppConfig& cfg,
                           const LiveStatus& status, const ThemePalette& pal, WeatherKind weather) {
  // Cyber corner brackets
  if (bandY == 0) {
    _band->drawFastHLine(4, 3, 12, pal.hud);
    _band->drawFastVLine(4, 3, 10, pal.hud);
    _band->drawFastHLine(TANK_W - 16, 3, 12, pal.hud);
    _band->drawFastVLine(TANK_W - 5, 3, 10, pal.hud);

    _band->setTextSize(1);
    // Top-left clock (NTP or boot fallback)
    char clockBuf[12];
    if (status.timeSynced) {
      snprintf(clockBuf, sizeof(clockBuf), "%02u:%02u", status.hour, status.minute);
    } else {
      uint32_t mins = millis() / 60000UL;
      snprintf(clockBuf, sizeof(clockBuf), "%02lu:%02lu", static_cast<unsigned long>((mins / 60) % 100), static_cast<unsigned long>(mins % 60));
    }
    _band->setTextColor(pal.hud);
    _band->setCursor(10, 7);
    _band->print(clockBuf);

    // Subtle blinking colon accent dot
    if ((static_cast<int>(engine.getTime() * 2.0f) & 1) == 0) {
      _band->drawPixel(43, 8, pal.accent);
    }

    // Top-right weather & temp badge
    char wBuf[20];
    if (status.weatherValid || cfg.weatherMode != WeatherMode::AUTO) {
      snprintf(wBuf, sizeof(wBuf), "%s %dC", weatherLabel(weather), static_cast<int>(roundf(status.tempC)));
    } else {
      snprintf(wBuf, sizeof(wBuf), "%s", weatherLabel(weather));
    }
    int16_t wx = TANK_W - 10 - static_cast<int16_t>(strlen(wBuf)) * 6;
    _band->setTextColor(pal.accent);
    _band->setCursor(max<int16_t>(60, wx), 7);
    _band->print(wBuf);

    // Wi-Fi status dot
    uint16_t dotCol = status.wifiConnected ? rgb565(60, 255, 130) : (status.apActive ? rgb565(255, 200, 60) : pal.hudDim);
    _band->fillCircle(TANK_W / 2, 10, 2, dotCol);
  }

  // Bottom minimal HUD bar
  int16_t botY = TANK_H - 14;
  if (botY >= bandY - 4 && botY < bandY + BAND_HEIGHT) {
    int16_t ly = botY - bandY;
    _band->drawFastHLine(4, TANK_H - 4 - bandY, 12, pal.hud);
    _band->drawFastVLine(4, TANK_H - 13 - bandY, 10, pal.hud);
    _band->drawFastHLine(TANK_W - 16, TANK_H - 4 - bandY, 12, pal.hud);
    _band->drawFastVLine(TANK_W - 5, TANK_H - 13 - bandY, 10, pal.hud);

    _band->setTextSize(1);
    _band->setTextColor(pal.hudDim);
    _band->setCursor(10, ly);
    _band->print(pal.name);

    // Fish count
    char infoBuf[20];
    snprintf(infoBuf, sizeof(infoBuf), "F:%u", cfg.fishCount);
    _band->setTextColor(pal.hud);
    _band->setCursor(TANK_W - 36, ly);
    _band->print(infoBuf);

    // Mini happiness bar centered
    int16_t barW = 48;
    int16_t bx = (TANK_W - barW) / 2;
    int16_t by = ly + 2;
    _band->drawRect(bx, by, barW, 5, pal.hudDim);
    int16_t fillW = (static_cast<int16_t>(status.happiness) * (barW - 2)) / 100;
    if (fillW > 0) {
      _band->fillRect(bx + 1, by + 1, fillW, 3, (status.happiness > 45) ? pal.hud : pal.accent);
    }
  }
}

void TankRenderer::applyPostFx(int16_t bandY, int16_t bandH, const TankEngine& engine,
                               bool glitchFx, uint8_t lightningAlpha) {
  uint16_t* buf = _band->getBuffer();

  // Lightning flash
  if (lightningAlpha > 0) {
    for (int32_t i = 0; i < static_cast<int32_t>(TANK_W) * bandH; i++) {
      buf[i] = blend565(buf[i], ST77XX_WHITE, lightningAlpha);
    }
  }

  // Horizontal glitch slice effect
  if (glitchFx && engine.getGlitch() > 0.0f) {
    uint32_t seed = static_cast<uint32_t>(bandY * 31) + static_cast<uint32_t>(millis() / 30);
    if ((seed % 3) == 0) {
      int16_t sliceY = seed % bandH;
      int16_t sliceH = min<int16_t>(bandH - sliceY, 2 + (seed % 5));
      int16_t shift = ((seed & 1) ? 1 : -1) * (4 + (seed % 10));
      for (int16_t y = sliceY; y < sliceY + sliceH; y++) {
        uint16_t* row = buf + y * TANK_W;
        if (shift > 0) {
          for (int16_t x = TANK_W - 1; x >= shift; x--) {
            row[x] = row[x - shift] ^ 0x0821;
          }
        } else {
          int16_t s = -shift;
          for (int16_t x = 0; x < TANK_W - s; x++) {
            row[x] = row[x + s] ^ 0x8010;
          }
        }
      }
    }
  }
}

void TankRenderer::renderWeatherScene(int16_t bandY, int16_t bandH, const TankEngine& engine,
                                      const AppConfig& cfg, const LiveStatus& status,
                                      const ThemePalette& pal, WeatherKind weather) {
  uint16_t* buf = _band->getBuffer();
  float t = engine.getTime();

  // Dark gradient background + scanlines
  for (int16_t ly = 0; ly < bandH; ly++) {
    int16_t y = bandY + ly;
    uint8_t p = static_cast<uint8_t>((y * 255) / max<int16_t>(1, TANK_H));
    uint16_t rowColor = blend565(pal.topBg, ST77XX_BLACK, 85 + (p >> 1));
    if ((y & 3) == 0) rowColor = scale565(rowColor, 224);
    uint16_t* row = buf + ly * TANK_W;
    for (int16_t x = 0; x < TANK_W; x++) row[x] = rowColor;
  }

  // Subtle ambient weather particles behind panel
  drawWeather(bandY, engine, pal, weather, 0, 0);

  // Header & corner frame
  _band->drawFastHLine(6, 6 - bandY, 18, pal.hud);
  _band->drawFastVLine(6, 6 - bandY, 14, pal.hud);
  _band->drawFastHLine(TANK_W - 24, 6 - bandY, 18, pal.hud);
  _band->drawFastVLine(TANK_W - 7, 6 - bandY, 14, pal.hud);

  _band->setTextSize(1);
  _band->setTextColor(pal.hudDim);
  _band->setCursor(14, 12 - bandY);
  _band->print("CYBER WEATHER");
  uint16_t wDot = status.wifiConnected ? rgb565(60, 255, 130) : rgb565(255, 200, 60);
  _band->fillCircle(TANK_W - 16, 15 - bandY, 3, wDot);

  // Animated big weather icon on left
  int16_t icx = 58, icy = 76 - bandY;
  if (weather == WeatherKind::CLEAR) {
    uint16_t sunCol = rgb565(255, 215, 55);
    _band->fillCircle(icx, icy, 16, sunCol);
    _band->fillCircle(icx, icy, 12, rgb565(255, 245, 150));
    for (int r = 0; r < 8; r++) {
      float a = t * 0.7f + r * 0.7854f;
      _band->drawLine(icx + static_cast<int16_t>(cosf(a) * 20), icy + static_cast<int16_t>(sinf(a) * 20),
                      icx + static_cast<int16_t>(cosf(a) * 27), icy + static_cast<int16_t>(sinf(a) * 27),
                      pal.accent);
    }
  } else {
    uint16_t cld = (weather == WeatherKind::STORM) ? rgb565(135, 150, 185) : pal.hud;
    int16_t drift = static_cast<int16_t>(sinf(t * 1.1f) * 3.0f);
    _band->fillCircle(icx - 14 + drift, icy + 2, 11, cld);
    _band->fillCircle(icx + drift, icy - 6, 15, cld);
    _band->fillCircle(icx + 15 + drift, icy + 2, 11, cld);
    _band->fillRect(icx - 15 + drift, icy + 1, 31, 12, cld);
    if (weather == WeatherKind::RAIN || weather == WeatherKind::STORM) {
      int16_t fall = static_cast<int16_t>(t * 36.0f) % 16;
      for (int k = -1; k <= 1; k++) {
        _band->drawLine(icx + k * 11 + drift, icy + 15 + fall, icx + k * 11 - 3 + drift, icy + 22 + fall, pal.rain);
      }
      if (weather == WeatherKind::STORM) {
        uint16_t bolt = (static_cast<int>(t * 4) % 5 == 0) ? ST77XX_WHITE : rgb565(255, 225, 60);
        _band->fillTriangle(icx + 2 + drift, icy + 6, icx - 6 + drift, icy + 19, icx + 1 + drift, icy + 19, bolt);
        _band->fillTriangle(icx + 5 + drift, icy + 16, icx - 4 + drift, icy + 31, icx + 1 + drift, icy + 16, bolt);
      }
    } else if (weather == WeatherKind::SNOW) {
      int16_t fall = static_cast<int16_t>(t * 18.0f) % 18;
      for (int k = -1; k <= 1; k++) {
        _band->fillCircle(icx + k * 11 + drift + static_cast<int16_t>(sinf(t * 2 + k) * 3), icy + 15 + fall, 2, ST77XX_WHITE);
      }
    }
  }

  // Big temperature readout on right
  char tempBuf[16];
  snprintf(tempBuf, sizeof(tempBuf), "%dC", static_cast<int>(roundf(status.tempC)));
  _band->setTextSize(4);
  _band->setTextColor(pal.hud);
  _band->setCursor(112, 54 - bandY);
  _band->print(tempBuf);

  _band->setTextSize(2);
  _band->setTextColor(pal.accent);
  _band->setCursor(114, 92 - bandY);
  _band->print(weatherLabel(weather));

  // Divider line
  _band->drawFastHLine(16, 122 - bandY, TANK_W - 32, pal.hudDim);

  // Two sleek telemetry cards: Humidity & Wind
  int16_t cy = 136 - bandY;
  int16_t cw = (TANK_W - 40) / 2;
  _band->fillRect(14, cy, cw, 50, scale565(pal.midBg, 180));
  _band->drawRect(14, cy, cw, 50, pal.hudDim);
  _band->setTextSize(1);
  _band->setTextColor(pal.hudDim);
  _band->setCursor(22, cy + 7);
  _band->print("HUMIDITY");
  char hBuf[12];
  snprintf(hBuf, sizeof(hBuf), "%d%%", static_cast<int>(roundf(status.humidity)));
  _band->setTextSize(2);
  _band->setTextColor(pal.hud);
  _band->setCursor(22, cy + 20);
  _band->print(hBuf);
  int16_t hFill = constrain(static_cast<int16_t>((status.humidity * (cw - 16)) / 100.0f), 0, cw - 16);
  _band->drawRect(22, cy + 40, cw - 16, 4, pal.hudDim);
  _band->fillRect(23, cy + 41, max<int16_t>(0, hFill - 2), 2, pal.hud);

  int16_t x2 = 26 + cw;
  _band->fillRect(x2, cy, cw, 50, scale565(pal.midBg, 180));
  _band->drawRect(x2, cy, cw, 50, pal.hudDim);
  _band->setTextSize(1);
  _band->setTextColor(pal.hudDim);
  _band->setCursor(x2 + 8, cy + 7);
  _band->print("WIND");
  char wBuf[16];
  snprintf(wBuf, sizeof(wBuf), "%dkm", static_cast<int>(roundf(status.windKmh)));
  _band->setTextSize(2);
  _band->setTextColor(pal.accent);
  _band->setCursor(x2 + 8, cy + 20);
  _band->print(wBuf);
  int16_t wFill = constrain(static_cast<int16_t>((status.windKmh / 45.0f) * (cw - 16)), 0, cw - 16);
  _band->drawRect(x2 + 8, cy + 40, cw - 16, 4, pal.hudDim);
  _band->fillRect(x2 + 9, cy + 41, max<int16_t>(0, wFill - 2), 2, pal.accent);

  // Bottom bar: Clock + Coords
  char footBuf[36];
  snprintf(footBuf, sizeof(footBuf), "%02u:%02u  %.2f, %.2f",
           status.hour, status.minute, cfg.latitude, cfg.longitude);
  _band->setTextSize(1);
  _band->setTextColor(pal.hudDim);
  _band->setCursor(16, TANK_H - 28 - bandY);
  _band->print(footBuf);
  _band->setTextColor(pal.hud);
  _band->setCursor(16, TANK_H - 15 - bandY);
  _band->print(status.wifiConnected ? status.ip : "AP: 192.168.4.1");

  applyPostFx(bandY, bandH, engine, cfg.glitchFx, static_cast<uint8_t>(constrain(engine.getLightning(), 0.0f, 1.0f) * 120.0f));
}

void TankRenderer::renderFireworksScene(int16_t bandY, int16_t bandH, const TankEngine& engine,
                                        const AppConfig& cfg, const LiveStatus& status,
                                        const ThemePalette& pal) {
  uint16_t* buf = _band->getBuffer();
  float t = engine.getTime();
  int16_t waterY = TANK_H - 38;

  // Deep night sky gradient with subtle city horizon glow
  for (int16_t ly = 0; ly < bandH; ly++) {
    int16_t y = bandY + ly;
    uint16_t rowColor;
    if (y < waterY) {
      uint8_t p = static_cast<uint8_t>((y * 255) / max<int16_t>(1, waterY));
      rowColor = blend565(rgb565(2, 3, 12), blend565(pal.topBg, pal.accent, 35), p >> 1);
    } else {
      uint8_t p = static_cast<uint8_t>(((y - waterY) * 255) / max<int16_t>(1, TANK_H - waterY));
      rowColor = blend565(pal.midBg, ST77XX_BLACK, p >> 1);
    }
    uint16_t* row = buf + ly * TANK_W;
    for (int16_t x = 0; x < TANK_W; x++) row[x] = rowColor;
  }

  // Twinkling stars in upper sky
  for (uint8_t s = 0; s < 22; s++) {
    int16_t sx = (s * 53 + 17) % TANK_W;
    int16_t sy = (s * 29 + 9) % (waterY - 40);
    if (sy >= bandY && sy < bandY + bandH) {
      uint16_t sc = ((static_cast<int>(t * 2.5f) + s) % 4 == 0) ? ST77XX_WHITE : pal.hudDim;
      _band->drawPixel(sx, sy - bandY, sc);
    }
  }

  // Floating glowing Sky Lanterns (孔明灯)
  const SkyLantern* lanterns = engine.getLanterns();
  for (uint8_t i = 0; i < MAX_LANTERNS; i++) {
    int16_t lx = static_cast<int16_t>(lanterns[i].x);
    int16_t ly = static_cast<int16_t>(lanterns[i].y) - bandY;
    if (ly < -16 || ly > bandH + 16) continue;
    int16_t w = static_cast<int16_t>(7 * lanterns[i].size);
    int16_t h = static_cast<int16_t>(9 * lanterns[i].size);
    bool flicker = ((static_cast<int>(t * 9.0f) + i) & 1) == 0;
    uint16_t outer = rgb565(255, 130, 35);
    uint16_t inner = flicker ? rgb565(255, 225, 110) : rgb565(255, 195, 75);
    _band->drawCircle(lx, ly, h, scale565(outer, 70));
    _band->fillRect(lx - w / 2, ly - h / 2, w, h, outer);
    _band->fillRect(lx - w / 2 + 1, ly - h / 2 + 2, max<int16_t>(1, w - 2), max<int16_t>(1, h - 3), inner);
    _band->drawPixel(lx, ly + h / 2 - 1, ST77XX_WHITE);
  }

  // Rising firework rockets
  const FireworkRocket* rockets = engine.getRockets();
  for (uint8_t i = 0; i < MAX_ROCKETS; i++) {
    if (!rockets[i].active) continue;
    int16_t rx = static_cast<int16_t>(rockets[i].x);
    int16_t ry = static_cast<int16_t>(rockets[i].y) - bandY;
    if (ry < -14 || ry > bandH + 14) continue;
    uint16_t rc = pal.fishColors[rockets[i].colorIdx];
    _band->drawLine(rx, ry, rx, ry + 10, rc);
    _band->fillRect(rx - 1, ry - 1, 2, 2, ST77XX_WHITE);
  }

  // Exploding multi-pattern sparks
  const FireworkSpark* sparks = engine.getSparks();
  for (uint8_t i = 0; i < MAX_FW_SPARKS; i++) {
    if (!sparks[i].active) continue;
    int16_t sx = static_cast<int16_t>(sparks[i].x);
    int16_t sy = static_cast<int16_t>(sparks[i].y) - bandY;
    if (sy < -6 || sy > bandH + 6) continue;
    float frac = sparks[i].life / max(0.01f, sparks[i].maxLife);
    uint16_t col = sparks[i].willow
                 ? blend565(rgb565(255, 195, 65), ST77XX_WHITE, static_cast<uint8_t>(frac * 150))
                 : blend565(pal.fishColors[sparks[i].colorIdx], ST77XX_WHITE, static_cast<uint8_t>(frac * 110));
    if (frac < 0.35f) col = scale565(col, static_cast<uint8_t>(frac * 550));
    // Tiny velocity streak trail
    int16_t tx2 = sx - static_cast<int16_t>(sparks[i].vx * 0.045f);
    int16_t ty2 = sy - static_cast<int16_t>(sparks[i].vy * 0.045f);
    _band->drawLine(sx, sy, tx2, ty2, scale565(col, 165));
    if (frac > 0.45f) {
      _band->fillRect(sx, sy, 2, 2, col);
    } else {
      _band->drawPixel(sx, sy, col);
    }
  }

  // Cyberpunk city skyline silhouette + glowing windows
  static const uint8_t bHeights[12] = { 24, 38, 18, 46, 30, 52, 26, 42, 32, 48, 22, 34 };
  int16_t bw = TANK_W / 12;
  for (int i = 0; i < 12; i++) {
    int16_t bx = i * bw;
    int16_t bh = bHeights[i];
    int16_t by = waterY - bh;
    if (waterY >= bandY && by < bandY + bandH) {
      _band->fillRect(bx, by - bandY, bw - 1, bh, rgb565(6, 8, 18));
      _band->drawFastHLine(bx, by - bandY, bw - 1, (i & 1) ? pal.hudDim : pal.accent);
      for (int wy = by + 5; wy < waterY - 4; wy += 7) {
        if (wy >= bandY - 2 && wy < bandY + bandH) {
          uint16_t wc = ((i * 7 + wy) % 3 == 0) ? pal.hud : rgb565(255, 195, 70);
          _band->drawFastHLine(bx + 3, wy - bandY, 3, wc);
          if (bw > 14) _band->drawFastHLine(bx + 9, wy - bandY, 3, pal.accent);
        }
      }
    }
  }

  // Calm water reflection shimmer below skyline
  if (waterY >= bandY - 2 && waterY < bandY + bandH) {
    _band->drawFastHLine(0, waterY - bandY, TANK_W, pal.hudDim);
  }
  for (int16_t y = waterY + 3; y < TANK_H; y += 5) {
    if (y >= bandY && y < bandY + bandH) {
      int16_t rx = static_cast<int16_t>((y * 37 + t * 28.0f)) % (TANK_W - 26);
      uint16_t rc = ((y / 5) & 1) ? pal.accent : rgb565(255, 180, 65);
      _band->drawFastHLine(rx, y - bandY, 18, scale565(rc, 120));
    }
  }

  if (cfg.showHud && bandY == 0) {
    _band->setTextSize(1);
    _band->setTextColor(pal.hud);
    char tBuf[12];
    snprintf(tBuf, sizeof(tBuf), "%02u:%02u", status.hour, status.minute);
    _band->setCursor(10, 7);
    _band->print(tBuf);
    _band->setTextColor(pal.accent);
    _band->setCursor(TANK_W - 64, 7);
    _band->print("FIREWORKS");
  }

  applyPostFx(bandY, bandH, engine, cfg.glitchFx, 0);
}

void TankRenderer::renderClockScene(int16_t bandY, int16_t bandH, const TankEngine& engine,
                                    const AppConfig& cfg, const LiveStatus& status,
                                    const ThemePalette& pal, WeatherKind weather) {
  static const char* kDays[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
  uint16_t* buf = _band->getBuffer();
  float t = engine.getTime();

  // Deep obsidian background with scanlines
  for (int16_t ly = 0; ly < bandH; ly++) {
    int16_t y = bandY + ly;
    uint16_t rowColor = blend565(ST77XX_BLACK, pal.midBg, 55);
    if ((y & 3) == 0) rowColor = scale565(rowColor, 200);
    uint16_t* row = buf + ly * TANK_W;
    for (int16_t x = 0; x < TANK_W; x++) row[x] = rowColor;
  }

  // Deterministic Matrix-style neon digital rain streams
  for (int16_t col = 0; col < TANK_W; col += 14) {
    float speed = 28.0f + ((col * 17) % 42);
    int16_t headY = static_cast<int16_t>(fmodf(t * speed + col * 11.0f, TANK_H + 64)) - 32;
    for (int k = 0; k < 8; k++) {
      int16_t dy = headY - k * 6;
      if (dy >= bandY && dy < bandY + bandH) {
        uint16_t c = (k == 0) ? ST77XX_WHITE : scale565(pal.hud, 165 - k * 19);
        _band->fillRect(col + 2, dy - bandY, 3, 4, c);
      }
    }
  }

  // Subtle dark center plate behind clock for crisp legibility
  _band->fillRect(14, 58 - bandY, TANK_W - 28, 92, scale565(ST77XX_BLACK, 200));
  _band->drawRect(14, 58 - bandY, TANK_W - 28, 92, pal.hudDim);
  _band->drawFastHLine(14, 58 - bandY, 26, pal.accent);
  _band->drawFastHLine(TANK_W - 40, 149 - bandY, 26, pal.hud);

  // Big HH:MM readout
  char hhBuf[4], mmBuf[4];
  snprintf(hhBuf, sizeof(hhBuf), "%02u", status.hour);
  snprintf(mmBuf, sizeof(mmBuf), "%02u", status.minute);

  _band->setTextSize(5);
  _band->setTextColor(pal.hud);
  _band->setCursor(28, 72 - bandY);
  _band->print(hhBuf);
  _band->setCursor(132, 72 - bandY);
  _band->print(mmBuf);

  // Blinking colon dots
  if ((status.second & 1) == 0 || !status.timeSynced) {
    _band->fillCircle(TANK_W / 2, 82 - bandY, 3, pal.accent);
    _band->fillCircle(TANK_W / 2, 99 - bandY, 3, pal.accent);
  }

  // Seconds progress bar
  int16_t sBarW = TANK_W - 60;
  int16_t sFill = (static_cast<int16_t>(status.second) * (sBarW - 2)) / 59;
  _band->drawRect(30, 120 - bandY, sBarW, 5, pal.hudDim);
  if (sFill > 0) _band->fillRect(31, 121 - bandY, sFill, 3, pal.accent);

  // Date & Weather line
  char dateBuf[32];
  snprintf(dateBuf, sizeof(dateBuf), "%04u-%02u-%02u  %s  %s %dC",
           status.year, status.month, status.day,
           kDays[status.wday % 7], weatherLabel(weather), static_cast<int>(roundf(status.tempC)));
  _band->setTextSize(1);
  _band->setTextColor(pal.hud);
  int16_t dx = max<int16_t>(18, (TANK_W - static_cast<int16_t>(strlen(dateBuf)) * 6) / 2);
  _band->setCursor(dx, 134 - bandY);
  _band->print(dateBuf);

  // Pulsing cyber spectrum equalizer bars along the bottom
  int16_t baseY = TANK_H - 10;
  for (int i = 0; i < 16; i++) {
    int16_t bh = 6 + static_cast<int16_t>((sinf(t * 4.5f + i * 0.7f) * 0.5f + 0.5f) * 34.0f);
    int16_t bx = 12 + i * ((TANK_W - 24) / 16);
    int16_t bw = 9;
    uint16_t col = (i % 3 == 0) ? pal.accent : pal.hud;
    _band->fillRect(bx, baseY - bh - bandY, bw, bh, scale565(col, 175));
    _band->drawFastHLine(bx, baseY - bh - bandY, bw, ST77XX_WHITE);
  }

  applyPostFx(bandY, bandH, engine, cfg.glitchFx, 0);
}
