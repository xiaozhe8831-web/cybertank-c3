#include <Arduino.h>
#include "config.h"
#include "types.h"
#include "storage.h"
#include "tank_engine.h"
#include "tank_renderer.h"
#include "net_manager.h"

static AppConfig gConfig;
static LiveStatus gStatus;
static StorageManager gStorage;
static TankEngine gEngine;
static TankRenderer gRenderer;
static NetManager gNet(gConfig, gStatus, gEngine, gRenderer, gStorage);

// 主按键状态机（GPIO9 BOOT）：
// - 长按 0.8s：切换场景（鲨鱼鱼缸 -> 天气看板 -> 烟花孔明灯 -> 矩阵时钟）
// - 短按：场景主交互（鱼缸=投喂，烟花=发射烟花，天气=刷新天气，时钟=切换主题）
// - 双击：场景副交互（鱼缸=敲缸惊吓，烟花=齐射烟花+放孔明灯，其他=Glitch特效）
struct ButtonTracker {
  bool rawLast = true;
  bool stable = true;
  uint32_t lastEdgeMs = 0;
  uint32_t pressedMs = 0;
  uint32_t lastReleaseMs = 0;
  bool waitingDouble = false;
  bool longFired = false;
};

static ButtonTracker gBtnMain;
static bool gTouchLast = false;
static uint32_t gTouchEdgeMs = 0;
static uint32_t gLastFrameMs = 0;

static void cycleTheme() {
  uint8_t next = (static_cast<uint8_t>(gConfig.theme) + 1) % static_cast<uint8_t>(ThemeId::COUNT);
  gConfig.theme = static_cast<ThemeId>(next);
  gEngine.triggerGlitch(0.20f);
  gStorage.save(gConfig);
  Serial.printf("[UI] Theme -> %s\n", themeName(gConfig.theme));
}

static void cycleScene() {
  uint8_t next = (static_cast<uint8_t>(gConfig.scene) + 1) % static_cast<uint8_t>(SceneId::COUNT);
  gConfig.scene = static_cast<SceneId>(next);
  gEngine.triggerGlitch(0.22f);
  if (gConfig.scene == SceneId::FIREWORKS) {
    gEngine.launchFirework(2, gStatus);
  }
  gStorage.save(gConfig);
  Serial.printf("[UI] Scene -> %s\n", sceneName(gConfig.scene));
}

static void handleShortPress() {
  switch (gConfig.scene) {
    case SceneId::TANK:
      gEngine.feed(5, gStatus);
      Serial.println("[UI] Short -> FEED");
      break;
    case SceneId::FIREWORKS:
      gEngine.launchFirework(2, gStatus);
      Serial.println("[UI] Short -> FIREWORK");
      break;
    case SceneId::WEATHER:
      gNet.requestWeatherRefresh();
      gEngine.triggerGlitch(0.14f);
      Serial.println("[UI] Short -> WEATHER REFRESH");
      break;
    case SceneId::CLOCK:
    default:
      cycleTheme();
      break;
  }
}

static void handleDoublePress() {
  switch (gConfig.scene) {
    case SceneId::TANK:
      gEngine.knock(TANK_W * 0.5f, TANK_H * 0.5f, gStatus);
      Serial.println("[UI] Double -> KNOCK");
      break;
    case SceneId::FIREWORKS:
      gEngine.launchFirework(4, gStatus);
      gEngine.releaseLanterns(4);
      Serial.println("[UI] Double -> SALVO + LANTERNS");
      break;
    default:
      gEngine.triggerGlitch(0.26f);
      cycleTheme();
      break;
  }
}

static void handleMainButton(uint32_t now) {
  bool rawPressed = (digitalRead(PIN_BTN_MAIN) == LOW);
  if (rawPressed != gBtnMain.rawLast) {
    gBtnMain.rawLast = rawPressed;
    gBtnMain.lastEdgeMs = now;
  }

  if ((now - gBtnMain.lastEdgeMs) >= BTN_DEBOUNCE_MS) {
    bool prev = gBtnMain.stable;
    gBtnMain.stable = !rawPressed;

    if (prev && !gBtnMain.stable) {
      gBtnMain.pressedMs = now;
      gBtnMain.longFired = false;
    } else if (!prev && gBtnMain.stable) {
      if (!gBtnMain.longFired) {
        if (gBtnMain.waitingDouble && (now - gBtnMain.lastReleaseMs) <= BTN_DOUBLE_MS) {
          gBtnMain.waitingDouble = false;
          handleDoublePress();
        } else {
          gBtnMain.waitingDouble = true;
          gBtnMain.lastReleaseMs = now;
        }
      }
    }
  }

  if (!gBtnMain.stable && !gBtnMain.longFired && (now - gBtnMain.pressedMs) >= BTN_LONG_MS) {
    gBtnMain.longFired = true;
    gBtnMain.waitingDouble = false;
    cycleScene();
  }

  if (gBtnMain.waitingDouble && gBtnMain.stable && (now - gBtnMain.lastReleaseMs) > BTN_DOUBLE_MS) {
    gBtnMain.waitingDouble = false;
    handleShortPress();
  }
}

static void handleTouchButton(uint32_t now) {
#if PIN_BTN_TOUCH >= 0
  #if TOUCH_ACTIVE_HIGH
    bool active = (digitalRead(PIN_BTN_TOUCH) == HIGH);
  #else
    bool active = (digitalRead(PIN_BTN_TOUCH) == LOW);
  #endif
  if (active != gTouchLast && (now - gTouchEdgeMs) >= 120) {
    gTouchLast = active;
    gTouchEdgeMs = now;
    if (active) {
      if (gConfig.scene == SceneId::TANK) {
        gEngine.knock(random(30, TANK_W - 30), random(40, TANK_H - 50), gStatus);
      } else if (gConfig.scene == SceneId::FIREWORKS) {
        gEngine.launchFirework(2, gStatus);
        gEngine.releaseLanterns(2);
      } else {
        cycleScene();
      }
    }
  }
#endif
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== CYBERTANK C3 BOOT ===");

  pinMode(PIN_BTN_MAIN, INPUT_PULLUP);
#if PIN_BTN_TOUCH >= 0
  #if TOUCH_ACTIVE_HIGH
    pinMode(PIN_BTN_TOUCH, INPUT_PULLDOWN);
  #else
    pinMode(PIN_BTN_TOUCH, INPUT_PULLUP);
  #endif
#endif

#if PIN_STATUS_LED >= 0
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, HIGH);
#endif

  gStorage.load(gConfig);

  if (!gRenderer.begin()) {
    Serial.println("[ERR] Failed to allocate band buffer!");
    while (true) {
      delay(1000);
    }
  }
  gRenderer.setBrightness(gConfig.brightness);
  gRenderer.showSplash("CYBERTANK", "CONNECTING NET...", gConfig.theme);

  gEngine.begin(gConfig.fishCount);
  gNet.begin();

  char sub[36];
  if (gStatus.wifiConnected) {
    snprintf(sub, sizeof(sub), "IP %s", gStatus.ip);
  } else {
    snprintf(sub, sizeof(sub), "AP: %s", AP_SSID);
  }
  gRenderer.showSplash("ONLINE", sub, gConfig.theme);
  delay(950);

  gLastFrameMs = millis();
}

void loop() {
  uint32_t now = millis();

  handleMainButton(now);
  handleTouchButton(now);
  gNet.loop();

  if (now - gLastFrameMs >= TARGET_FRAME_MS) {
    float dt = static_cast<float>(now - gLastFrameMs) / 1000.0f;
    gLastFrameMs = now;
    gEngine.update(dt, gConfig, gStatus);
    gRenderer.render(gEngine, gConfig, gStatus);
  }
}
