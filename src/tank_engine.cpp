#include "tank_engine.h"
#include <math.h>

static inline float randf(float a, float b) {
  return a + (b - a) * (static_cast<float>(random(0, 10001)) / 10000.0f);
}

void TankEngine::begin(uint8_t fishCount) {
  randomSeed(esp_random());
  _waterLine = (TANK_H >= 200) ? 26.0f : 20.0f;
  _floorY = TANK_H - ((TANK_H >= 200) ? 34.0f : 22.0f);

  for (uint8_t i = 0; i < MAX_FISH; i++) {
    spawnFish(i);
    _fish[i].active = (i < fishCount);
  }

  for (uint8_t i = 0; i < MAX_BUBBLES; i++) {
    resetBubble(i, true);
  }

  for (uint8_t i = 0; i < MAX_RAIN; i++) {
    resetRain(i, true);
  }

  // Distribute glowing kelp across tank width
  for (uint8_t i = 0; i < MAX_KELP; i++) {
    float frac = (static_cast<float>(i) + 0.45f) / static_cast<float>(MAX_KELP);
    _kelp[i].x = 14.0f + frac * (TANK_W - 28.0f) + randf(-6.0f, 6.0f);
    _kelp[i].segments = 5 + (i % 4);
    _kelp[i].segLen = (TANK_H >= 200) ? (8 + (i % 3) * 2) : (5 + (i % 2));
    _kelp[i].phase = randf(0.0f, 6.2831f);
    _kelp[i].altColor = (i % 2 == 1);
  }
}

void TankEngine::spawnFish(uint8_t i) {
  FishEntity& f = _fish[i];
  f.x = randf(26.0f, TANK_W - 26.0f);
  f.y = randf(_waterLine + 24.0f, _floorY - 18.0f);
  f.dir = (random(0, 2) == 0) ? 1 : -1;
  f.depth = 0.72f + (static_cast<float>(i % 4) / 3.0f) * 0.28f;
  f.baseSpeed = randf(17.0f, 35.0f) * (0.85f + f.depth * 0.2f);
  f.vx = f.baseSpeed * f.dir;
  f.vy = 0.0f;
  f.size = randf(0.90f, 1.24f) * (0.82f + f.depth * 0.22f);
  f.phase = randf(0.0f, 6.2831f);
  f.finPhase = randf(0.0f, 6.2831f);
  f.gillPhase = randf(0.0f, 6.2831f);
  f.pitch = 0.0f;
  f.turnScale = static_cast<float>(f.dir);
  f.burstPhase = randf(0.0f, 6.2831f);
  f.breathTimer = randf(2.5f, 8.0f);
  f.targetY = f.y;
  f.scaredTimer = 0.0f;
  f.eatFlash = 0.0f;
  f.colorIdx = i % 4;
  f.species = static_cast<FishSpecies>(i % 4);
  f.state = FishState::CRUISE;
}

void TankEngine::setFishCount(uint8_t fishCount) {
  fishCount = constrain(fishCount, 1, MAX_FISH);
  for (uint8_t i = 0; i < MAX_FISH; i++) {
    bool shouldActive = (i < fishCount);
    if (shouldActive && !_fish[i].active) {
      spawnFish(i);
      _fish[i].active = true;
      for (uint8_t p = 0; p < 5; p++) {
        spawnParticle(_fish[i].x, _fish[i].y, randf(-28, 28), randf(-28, 28), 0.65f, 1);
      }
    } else {
      _fish[i].active = shouldActive;
    }
  }
}

void TankEngine::resetBubble(uint8_t i, bool randomY) {
  Bubble& b = _bubbles[i];
  // Cluster bubbles slightly around two cyber vents for realism
  float ventX = (i % 3 == 0) ? (TANK_W * 0.22f) : (i % 3 == 1 ? TANK_W * 0.78f : randf(16, TANK_W - 16));
  b.x = ventX + randf(-16.0f, 16.0f);
  b.x = constrain(b.x, 8.0f, TANK_W - 8.0f);
  b.y = randomY ? randf(_waterLine + 4.0f, _floorY + 6.0f) : (_floorY + randf(0.0f, 10.0f));
  b.vy = randf(18.0f, 44.0f);
  b.wobble = randf(0.0f, 6.2831f);
  b.r = (random(0, 10) < 3) ? 3 : ((random(0, 10) < 6) ? 2 : 1);
}

void TankEngine::resetRain(uint8_t i, bool randomY) {
  RainDrop& d = _rain[i];
  d.x = randf(-10.0f, TANK_W + 20.0f);
  d.y = randomY ? randf(-10.0f, _waterLine + 24.0f) : randf(-28.0f, -2.0f);
  d.speed = randf(75.0f, 130.0f);
  d.len = 6 + random(0, 7);
}

void TankEngine::spawnParticle(float x, float y, float vx, float vy, float life, uint8_t colorType) {
  for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
    if (!_particles[i].active) {
      _particles[i].active = true;
      _particles[i].x = x;
      _particles[i].y = y;
      _particles[i].vx = vx;
      _particles[i].vy = vy;
      _particles[i].life = life;
      _particles[i].maxLife = life;
      _particles[i].colorType = colorType;
      return;
    }
  }
}

void TankEngine::spawnRipple(float x, float y, float maxR, uint8_t style) {
  for (uint8_t i = 0; i < MAX_RIPPLES; i++) {
    if (!_ripples[i].active) {
      _ripples[i].active = true;
      _ripples[i].x = x;
      _ripples[i].y = y;
      _ripples[i].r = 2.0f;
      _ripples[i].maxR = maxR;
      _ripples[i].style = style;
      return;
    }
  }
}

void TankEngine::feed(uint8_t count, LiveStatus& status) {
  uint8_t spawned = 0;
  for (uint8_t i = 0; i < MAX_PELLETS && spawned < count; i++) {
    if (!_pellets[i].active) {
      _pellets[i].active = true;
      _pellets[i].x = randf(24.0f, TANK_W - 24.0f);
      _pellets[i].y = _waterLine + randf(-4.0f, 3.0f);
      _pellets[i].vy = randf(14.0f, 24.0f);
      _pellets[i].wobble = randf(0.0f, 6.2831f);
      _pellets[i].life = 700;
      spawnRipple(_pellets[i].x, _waterLine, 12.0f, 0);
      spawned++;
    }
  }
  status.feedCount++;
  status.lastFeedMs = millis();
  status.hunger = (status.hunger > 18) ? (status.hunger - 18) : 0;
  status.happiness = min<uint8_t>(100, status.happiness + 4);
}

void TankEngine::knock(float x, float y, LiveStatus& status) {
  _shakeTimer = 0.42f;
  _glitchTimer = 0.34f;
  spawnRipple(x, y, 64.0f, 1);

  for (uint8_t p = 0; p < 10; p++) {
    float ang = (6.2831f * p) / 10.0f;
    spawnParticle(x, y, cosf(ang) * randf(35, 75), sinf(ang) * randf(35, 75), 0.48f, 2);
  }

  for (uint8_t i = 0; i < MAX_FISH; i++) {
    FishEntity& f = _fish[i];
    if (!f.active) continue;
    float dx = f.x - x;
    float dy = f.y - y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 1.0f) {
      dx = (i % 2 == 0) ? 1.0f : -1.0f;
      dy = -0.3f;
      dist = 1.0f;
    }
    float burst = 115.0f;
    f.vx = (dx / dist) * burst;
    f.vy = (dy / dist) * (burst * 0.65f);
    f.dir = (f.vx >= 0.0f) ? 1 : -1;
    f.scaredTimer = randf(1.4f, 2.3f);
    f.state = FishState::SCARED;
  }

  status.knockCount++;
  status.happiness = (status.happiness > 3) ? (status.happiness - 3) : 10;
}

void TankEngine::triggerGlitch(float durationSec) {
  _glitchTimer = max(_glitchTimer, durationSec);
}

WeatherKind TankEngine::activeWeather(const AppConfig& cfg, const LiveStatus& status) const {
  switch (cfg.weatherMode) {
    case WeatherMode::CLEAR:  return WeatherKind::CLEAR;
    case WeatherMode::CLOUDY: return WeatherKind::CLOUDY;
    case WeatherMode::RAIN:   return WeatherKind::RAIN;
    case WeatherMode::STORM:  return WeatherKind::STORM;
    case WeatherMode::SNOW:   return WeatherKind::SNOW;
    case WeatherMode::AUTO:
    default:
      return status.weatherValid ? status.apiWeather : WeatherKind::RAIN; // 赛博默认细雨氛围
  }
}

void TankEngine::update(float dt, const AppConfig& cfg, LiveStatus& status) {
  if (dt > 0.1f) dt = 0.1f;
  _simTime += dt;

  if (_shakeTimer > 0.0f) _shakeTimer = max(0.0f, _shakeTimer - dt);
  if (_glitchTimer > 0.0f) _glitchTimer = max(0.0f, _glitchTimer - dt);
  if (_lightning > 0.0f) _lightning = max(0.0f, _lightning - dt * 3.2f);

  // Subtle ambient hunger drift
  _hungerAccum += dt;
  if (_hungerAccum >= 45.0f) {
    _hungerAccum = 0.0f;
    if (status.hunger < 98) status.hunger++;
  }

  // Occasional subtle random glitch when enabled
  if (cfg.glitchFx && _glitchTimer <= 0.0f && random(0, 420) == 0) {
    _glitchTimer = randf(0.08f, 0.18f);
  }

  WeatherKind w = activeWeather(cfg, status);

  // Storm lightning flashes
  if (w == WeatherKind::STORM) {
    _nextLightning -= dt;
    if (_nextLightning <= 0.0f) {
      _lightning = 1.0f;
      if (cfg.glitchFx) _glitchTimer = max(_glitchTimer, 0.14f);
      _nextLightning = randf(4.5f, 11.0f);
    }
  }

  // Night calmness factor (23:00 - 05:59)
  bool isNight = status.timeSynced && (status.hour >= 23 || status.hour < 6);
  float pace = isNight ? 0.68f : 1.0f;

  // Update pellets
  for (uint8_t i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = _pellets[i];
    if (!p.active) continue;
    p.y += p.vy * dt;
    p.x += sinf(_simTime * 3.2f + p.wobble) * 10.0f * dt;
    p.x = constrain(p.x, 8.0f, TANK_W - 8.0f);
    if (p.y >= _floorY + 2.0f) {
      p.y = _floorY + 2.0f;
      p.vy = 0.0f;
    }
    if (p.life > 0) p.life--;
    if (p.life == 0) p.active = false;
  }

  // Update fish AI with organic burst-and-glide, separation, pitch & 2.5D turnScale
  for (uint8_t i = 0; i < MAX_FISH; i++) {
    FishEntity& f = _fish[i];
    if (!f.active) continue;

    const bool isShark = (f.species == FishSpecies::SHARK);
    float speed = sqrtf(f.vx * f.vx + f.vy * f.vy);
    float tailRate = isShark
                   ? ((f.state == FishState::SCARED) ? 14.0f : (f.state == FishState::SEEK ? 9.5f : (3.3f + speed * 0.09f)))
                   : ((f.state == FishState::SCARED) ? 22.0f : (f.state == FishState::SEEK ? 14.0f : (4.8f + speed * 0.14f)));
    f.phase += dt * tailRate;
    f.finPhase += dt * (isShark ? (2.2f + speed * 0.04f) : (3.6f + speed * 0.06f));
    f.gillPhase += dt * (f.state == FishState::SCARED ? 6.5f : (isShark ? 2.1f : 2.8f));
    f.burstPhase += dt * (isShark ? 0.72f : 1.15f);
    if (f.eatFlash > 0.0f) f.eatFlash = max(0.0f, f.eatFlash - dt * 3.0f);

    if (f.scaredTimer > 0.0f) {
      f.scaredTimer -= dt;
      f.vx *= (1.0f - dt * 1.4f);
      f.vy *= (1.0f - dt * 1.8f);
      if (f.scaredTimer <= 0.0f) {
        f.state = FishState::CRUISE;
      }
    } else {
      // Find nearest active food pellet
      int bestPellet = -1;
      float bestDistSq = 180.0f * 180.0f;
      for (uint8_t j = 0; j < MAX_PELLETS; j++) {
        if (!_pellets[j].active) continue;
        float dx = _pellets[j].x - f.x;
        float dy = _pellets[j].y - f.y;
        float dsq = dx * dx + dy * dy;
        if (dsq < bestDistSq) {
          bestDistSq = dsq;
          bestPellet = j;
        }
      }

      if (bestPellet >= 0) {
        f.state = FishState::SEEK;
        Pellet& p = _pellets[bestPellet];
        float dx = p.x - f.x;
        float dy = p.y - f.y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist < (isShark ? 15.0f : 11.0f) * f.size) {
          p.active = false;
          f.eatFlash = 1.0f;
          status.happiness = min<uint8_t>(100, status.happiness + 1);
          for (uint8_t k = 0; k < (isShark ? 8 : 5); k++) {
            spawnParticle(p.x, p.y, randf(-34, 34), randf(-35, 14), 0.48f, isShark ? 1 : 0);
          }
        } else {
          float seekSpeed = f.baseSpeed * (isShark ? 2.35f : 2.15f);
          float tvx = (dx / dist) * seekSpeed;
          float tvy = (dy / dist) * seekSpeed;
          f.vx += (tvx - f.vx) * dt * (isShark ? 3.8f : 4.5f);
          f.vy += (tvy - f.vy) * dt * (isShark ? 3.8f : 4.5f);
        }
      } else {
        f.state = FishState::CRUISE;
        // Occasional gentle depth or direction wander
        if (random(0, isShark ? 200 : 150) == 0) {
          f.targetY = isShark ? randf(_waterLine + 32.0f, _floorY - 26.0f)
                              : randf(_waterLine + 20.0f, _floorY - 14.0f);
        }
        // Subtle burst-and-glide swimming cadence
        float glide = 0.78f + 0.36f * max(0.0f, sinf(f.burstPhase));
        float desiredVx = f.baseSpeed * pace * glide * f.dir;
        float desiredVy = (f.targetY - f.y) * 0.85f + sinf(_simTime * 1.3f + f.phase * 0.18f) * 5.0f;

        // Soft separation from nearby fish; smaller fish actively give way to sharks!
        for (uint8_t j = 0; j < MAX_FISH; j++) {
          if (j == i || !_fish[j].active) continue;
          const bool otherIsShark = (_fish[j].species == FishSpecies::SHARK);
          float sdx = f.x - _fish[j].x;
          float sdy = f.y - _fish[j].y;
          float dsq = sdx * sdx + sdy * sdy;

          if (!isShark && otherIsShark && dsq > 1.0f && dsq < 46.0f * 46.0f) {
            float d = sqrtf(dsq);
            float evade = (46.0f - d) * 1.95f;
            desiredVx += (sdx / d) * evade;
            desiredVy += (sdy / d) * evade * 1.15f;
          } else if (!isShark && fabsf(_fish[j].depth - f.depth) <= 0.18f && dsq > 1.0f && dsq < 28.0f * 28.0f) {
            float d = sqrtf(dsq);
            float push = (28.0f - d) * 0.8f;
            desiredVx += (sdx / d) * push;
            desiredVy += (sdy / d) * push * 0.7f;
          } else if (isShark && otherIsShark && dsq > 1.0f && dsq < 54.0f * 54.0f) {
            float d = sqrtf(dsq);
            float push = (54.0f - d) * 0.55f;
            desiredVx += (sdx / d) * push;
            desiredVy += (sdy / d) * push * 0.6f;
          }
        }

        f.vx += (desiredVx - f.vx) * dt * (isShark ? 1.8f : 2.4f);
        f.vy += (desiredVy - f.vy) * dt * (isShark ? 1.8f : 2.4f);
      }
    }

    f.x += f.vx * dt;
    f.y += f.vy * dt;

    float marginX = (isShark ? 31.0f : 22.0f) * f.size;
    if (f.x < marginX) {
      f.x = marginX;
      f.vx = fabsf(f.vx) * 0.85f + 6.0f;
      f.dir = 1;
    } else if (f.x > TANK_W - marginX) {
      f.x = TANK_W - marginX;
      f.vx = -fabsf(f.vx) * 0.85f - 6.0f;
      f.dir = -1;
    } else if (fabsf(f.vx) > 5.0f) {
      f.dir = (f.vx >= 0.0f) ? 1 : -1;
    }

    // Smooth 2.5D turnaround scale (-1 .. +1) and pitch angle
    float turnLerp = min(1.0f, dt * 7.5f);
    f.turnScale += (static_cast<float>(f.dir) - f.turnScale) * turnLerp;
    if (fabsf(f.turnScale) < 0.06f) {
      f.turnScale = (f.dir >= 0) ? 0.06f : -0.06f;
    }

    float targetPitch = atan2f(f.vy, max(12.0f, fabsf(f.vx)));
    targetPitch = constrain(targetPitch, -0.58f, 0.58f);
    f.pitch += (targetPitch - f.pitch) * min(1.0f, dt * 5.2f);

    float minY = _waterLine + 16.0f;
    float maxY = _floorY - 14.0f;
    if (f.y < minY) {
      f.y = minY;
      f.vy = fabsf(f.vy) * 0.45f;
    } else if (f.y > maxY) {
      f.y = maxY;
      f.vy = -fabsf(f.vy) * 0.45f;
    }

    // Occasional tiny breathing bubble from the fish's mouth
    f.breathTimer -= dt;
    if (f.breathTimer <= 0.0f) {
      f.breathTimer = randf(3.2f, 9.5f);
      float mouthX = f.x + f.turnScale * 12.0f * f.size * cosf(f.pitch);
      float mouthY = f.y + 12.0f * f.size * sinf(f.pitch) - 1.0f;
      if (mouthY > _waterLine + 4.0f) {
        spawnParticle(mouthX, mouthY, randf(-3.0f, 3.0f), randf(-22.0f, -12.0f), randf(0.8f, 1.4f), 3);
      }
    }
  }

  // Update rising bubbles
  for (uint8_t i = 0; i < MAX_BUBBLES; i++) {
    Bubble& b = _bubbles[i];
    b.y -= b.vy * dt;
    b.x += sinf(_simTime * 2.8f + b.wobble) * 8.0f * dt;
    if (b.y <= _waterLine) {
      if (b.r >= 2) {
        spawnRipple(b.x, _waterLine, 8.0f, 0);
      }
      resetBubble(i, false);
    }
  }

  // Update weather particles
  uint8_t activeDrops = (w == WeatherKind::STORM) ? MAX_RAIN : (w == WeatherKind::RAIN ? 18 : (w == WeatherKind::SNOW ? 16 : 0));
  for (uint8_t i = 0; i < activeDrops; i++) {
    RainDrop& d = _rain[i];
    if (w == WeatherKind::SNOW) {
      d.y += d.speed * 0.22f * dt;
      d.x += sinf(_simTime * 1.8f + i) * 14.0f * dt;
      if (d.y > _floorY) {
        resetRain(i, false);
      }
    } else {
      d.y += d.speed * dt;
      d.x -= d.speed * 0.22f * dt;
      if (d.y >= _waterLine) {
        if (random(0, 4) == 0) {
          spawnRipple(constrain(d.x, 6.0f, TANK_W - 6.0f), _waterLine, 9.0f, 0);
        }
        resetRain(i, false);
      }
    }
  }

  // Update particles (colorType==3 floats upward like a mouth breath bubble)
  for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
    Particle& p = _particles[i];
    if (!p.active) continue;
    if (p.colorType == 3) {
      p.x += (p.vx + sinf(_simTime * 7.0f + i) * 7.0f) * dt;
      p.y += p.vy * dt;
      if (p.y <= _waterLine) p.life = 0.0f;
    } else {
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      p.vx *= 0.94f;
      p.vy *= 0.94f;
    }
    p.life -= dt;
    if (p.life <= 0.0f) p.active = false;
  }

  // Update ripples
  for (uint8_t i = 0; i < MAX_RIPPLES; i++) {
    Ripple& r = _ripples[i];
    if (!r.active) continue;
    r.r += (r.style == 1 ? 110.0f : 26.0f) * dt;
    if (r.r >= r.maxR) r.active = false;
  }

  if (cfg.scene == SceneId::FIREWORKS) {
    updateFireworks(dt, status);
  }
}

void TankEngine::resetLantern(uint8_t i, bool randomY) {
  SkyLantern& l = _lanterns[i];
  l.x = randf(18.0f, TANK_W - 18.0f);
  l.y = randomY ? randf(26.0f, TANK_H - 42.0f) : (TANK_H - 36.0f + randf(0.0f, 18.0f));
  l.vy = randf(9.0f, 17.5f);
  l.wobble = randf(0.0f, 6.2831f);
  l.size = randf(0.85f, 1.30f);
}

void TankEngine::launchFirework(uint8_t count, LiveStatus& status) {
  uint8_t spawned = 0;
  for (uint8_t i = 0; i < MAX_ROCKETS && spawned < count; i++) {
    if (!_rockets[i].active) {
      _rockets[i].active = true;
      _rockets[i].x = randf(30.0f, TANK_W - 30.0f);
      _rockets[i].y = TANK_H - 40.0f;
      _rockets[i].vy = randf(125.0f, 165.0f);
      _rockets[i].targetY = randf(32.0f, TANK_H * 0.50f);
      _rockets[i].colorIdx = random(0, 4);
      _rockets[i].pattern = random(0, 3);
      spawned++;
      status.launchCount++;
    }
  }
}

void TankEngine::releaseLanterns(uint8_t count) {
  for (uint8_t i = 0; i < count && i < MAX_LANTERNS; i++) {
    uint8_t idx = random(0, MAX_LANTERNS);
    _lanterns[idx].x = randf(24.0f, TANK_W - 24.0f);
    _lanterns[idx].y = TANK_H - 38.0f + randf(-4.0f, 6.0f);
    _lanterns[idx].vy = randf(12.0f, 20.0f);
  }
}

void TankEngine::explodeRocket(const FireworkRocket& r) {
  uint8_t n = (r.pattern == 1) ? 18 : 22;
  uint8_t spawned = 0;
  for (uint8_t i = 0; i < MAX_FW_SPARKS && spawned < n; i++) {
    if (_sparks[i].active) continue;
    float ang = (r.pattern == 1)
              ? ((6.2831f * spawned) / static_cast<float>(n))
              : randf(0.0f, 6.2831f);
    float spd = (r.pattern == 1) ? randf(48.0f, 56.0f)
              : (r.pattern == 2 ? randf(24.0f, 58.0f) : randf(20.0f, 68.0f));
    FireworkSpark& sp = _sparks[i];
    sp.active = true;
    sp.x = r.x;
    sp.y = r.y;
    sp.vx = cosf(ang) * spd;
    sp.vy = sinf(ang) * spd - (r.pattern == 2 ? 12.0f : 0.0f);
    sp.maxLife = (r.pattern == 2) ? randf(1.25f, 1.85f) : randf(0.75f, 1.20f);
    sp.life = sp.maxLife;
    sp.colorIdx = (r.pattern == 0 && (spawned & 1)) ? ((r.colorIdx + 1) % 4) : r.colorIdx;
    sp.willow = (r.pattern == 2);
    spawned++;
  }
}

void TankEngine::updateFireworks(float dt, LiveStatus& status) {
  _nextRocket -= dt;
  if (_nextRocket <= 0.0f) {
    launchFirework(random(1, 3), status);
    _nextRocket = randf(1.1f, 2.5f);
  }

  for (uint8_t i = 0; i < MAX_ROCKETS; i++) {
    FireworkRocket& r = _rockets[i];
    if (!r.active) continue;
    r.y -= r.vy * dt;
    r.vy *= (1.0f - dt * 0.55f);
    if (r.y <= r.targetY || r.vy < 26.0f) {
      explodeRocket(r);
      r.active = false;
    }
  }

  for (uint8_t i = 0; i < MAX_FW_SPARKS; i++) {
    FireworkSpark& sp = _sparks[i];
    if (!sp.active) continue;
    sp.x += sp.vx * dt;
    sp.y += sp.vy * dt;
    sp.vx *= (sp.willow ? 0.965f : 0.955f);
    sp.vy += (sp.willow ? 46.0f : 34.0f) * dt;
    sp.life -= dt;
    if (sp.life <= 0.0f || sp.y > TANK_H) {
      sp.active = false;
    }
  }

  for (uint8_t i = 0; i < MAX_LANTERNS; i++) {
    SkyLantern& l = _lanterns[i];
    l.y -= l.vy * dt;
    l.x += sinf(_simTime * 0.95f + l.wobble) * 6.5f * dt;
    if (l.y < -14.0f) {
      resetLantern(i, false);
    }
  }
}
