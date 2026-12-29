#pragma once

#include <Arduino.h>
#include "config.h"
#include "types.h"

struct FishEntity {
  bool active;
  float x;
  float y;
  float vx;
  float vy;
  float baseSpeed;
  float size;        // 0.85 .. 1.32
  float depth;       // 0.72 (far) .. 1.0 (near)
  float phase;       // spine/tail undulation phase
  float finPhase;    // pectoral fin rowing phase
  float gillPhase;   // operculum breathing phase
  float pitch;       // vertical tilt angle (radians)
  float turnScale;   // smooth -1..+1 horizontal facing for 2.5D turns
  float burstPhase;  // burst-and-glide cadence
  float breathTimer; // occasional tiny mouth bubble
  float targetY;
  float scaredTimer;
  float eatFlash;
  int8_t dir;        // +1 right, -1 left
  uint8_t colorIdx;  // 0..3
  FishSpecies species;
  FishState state;
};

struct Pellet {
  bool active;
  float x;
  float y;
  float vy;
  float wobble;
  uint16_t life;
};

struct Bubble {
  float x;
  float y;
  float vy;
  float wobble;
  uint8_t r;
};

struct Particle {
  bool active;
  float x;
  float y;
  float vx;
  float vy;
  float life;
  float maxLife;
  uint8_t colorType; // 0=food, 1=accent, 2=hud, 3=breath bubble
};

struct RainDrop {
  float x;
  float y;
  float speed;
  uint8_t len;
};

struct Ripple {
  bool active;
  float x;
  float y;
  float r;
  float maxR;
  uint8_t style; // 0=water surface, 1=knock shockwave
};

struct Kelp {
  float x;
  uint8_t segments;
  uint8_t segLen;
  float phase;
  bool altColor;
};

struct FireworkRocket {
  bool active;
  float x;
  float y;
  float vy;
  float targetY;
  uint8_t colorIdx;
  uint8_t pattern;  // 0=chrysanthemum, 1=ring, 2=willow
};

struct FireworkSpark {
  bool active;
  float x;
  float y;
  float vx;
  float vy;
  float life;
  float maxLife;
  uint8_t colorIdx;
  bool willow;
};

struct SkyLantern {
  float x;
  float y;
  float vy;
  float wobble;
  float size;
};

#define MAX_ROCKETS   5
#define MAX_FW_SPARKS 64
#define MAX_LANTERNS  8

class TankEngine {
public:
  void begin(uint8_t fishCount);
  void setFishCount(uint8_t fishCount);
  void update(float dt, const AppConfig& cfg, LiveStatus& status);

  void feed(uint8_t count, LiveStatus& status);
  void knock(float x, float y, LiveStatus& status);
  void launchFirework(uint8_t count, LiveStatus& status);
  void releaseLanterns(uint8_t count);
  void triggerGlitch(float durationSec);

  WeatherKind activeWeather(const AppConfig& cfg, const LiveStatus& status) const;

  const FishEntity* getFish() const { return _fish; }
  const Pellet* getPellets() const { return _pellets; }
  const Bubble* getBubbles() const { return _bubbles; }
  const Particle* getParticles() const { return _particles; }
  const RainDrop* getRain() const { return _rain; }
  const Ripple* getRipples() const { return _ripples; }
  const Kelp* getKelp() const { return _kelp; }
  const FireworkRocket* getRockets() const { return _rockets; }
  const FireworkSpark* getSparks() const { return _sparks; }
  const SkyLantern* getLanterns() const { return _lanterns; }

  float getTime() const { return _simTime; }
  float getShake() const { return _shakeTimer; }
  float getGlitch() const { return _glitchTimer; }
  float getLightning() const { return _lightning; }
  float getWaterLine() const { return _waterLine; }
  float getFloorY() const { return _floorY; }

private:
  void spawnFish(uint8_t idx);
  void resetBubble(uint8_t idx, bool randomY);
  void resetRain(uint8_t idx, bool randomY);
  void resetLantern(uint8_t idx, bool randomY);
  void explodeRocket(const FireworkRocket& r);
  void updateFireworks(float dt, LiveStatus& status);
  void spawnParticle(float x, float y, float vx, float vy, float life, uint8_t colorType);
  void spawnRipple(float x, float y, float maxR, uint8_t style);

  FishEntity _fish[MAX_FISH]{};
  Pellet _pellets[MAX_PELLETS]{};
  Bubble _bubbles[MAX_BUBBLES]{};
  Particle _particles[MAX_PARTICLES]{};
  RainDrop _rain[MAX_RAIN]{};
  Ripple _ripples[MAX_RIPPLES]{};
  Kelp _kelp[MAX_KELP]{};
  FireworkRocket _rockets[MAX_ROCKETS]{};
  FireworkSpark _sparks[MAX_FW_SPARKS]{};
  SkyLantern _lanterns[MAX_LANTERNS]{};

  float _simTime = 0.0f;
  float _shakeTimer = 0.0f;
  float _glitchTimer = 0.0f;
  float _lightning = 0.0f;
  float _nextLightning = 6.0f;
  float _nextRocket = 1.0f;
  float _hungerAccum = 0.0f;
  float _waterLine = 26.0f;
  float _floorY = TANK_H - 36.0f;
};
