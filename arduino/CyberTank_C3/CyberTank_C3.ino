/*
 * ============================================================================
 *  CyberTank C3 — ESP32-C3 SuperMini + 1.54" ST7789 (240x240)
 *  四场景赛博桌面终端（单文件 Arduino IDE 工程，打开即可编译上传）
 * ============================================================================
 *
 *  包含场景（长按板载 BOOT / GPIO9 键 0.8s 循环切换）：
 *    1. 鲨鱼鱼缸：赛博鲨鱼领衔 + 4 种骨骼拟真鱼 + 投喂/敲缸 + 天气雨雪
 *    2. 天气看板：Open-Meteo 实时温度/湿度/风速（免 API Key）+ 动态图标
 *    3. 烟花孔明灯：城市剪影 + 水面倒影 + 多形态霓虹烟花 + 暖光孔明灯
 *    4. 矩阵时钟：数字雨背景 + 大号 NTP 时钟 + 日期星期 + 动态频谱柱
 *
 *  【硬件接线：ESP32-C3 SuperMini + 1.54寸 ST7789 240x240】
 *    VCC       -> 3V3      （切勿接 5V！）
 *    GND       -> GND
 *    SCL / SCK -> GPIO 8   （与板载蓝灯复用，刷屏时蓝灯可能微闪属正常现象）
 *    SDA / MOSI-> GPIO 10
 *    RES / RST -> GPIO 2
 *    DC        -> GPIO 1
 *    CS        -> GPIO 4
 *    BL / BLK  -> 3V3      （常亮，程序自动启用软件亮度调节）
 *    板载 BOOT -> GPIO 9   （短按=主交互 / 双击=副交互 / 长按0.8s=切换场景）
 *
 *  【Arduino IDE 编译设置】
 *    1. 安装开发板：esp32 by Espressif Systems（推荐 2.x / 3.x 最新版）
 *    2. 在「库管理」中搜索并安装以下 3 个库：
 *       - Adafruit GFX Library
 *       - Adafruit ST7735 and ST7789 Library
 *       - ArduinoJson （7.x 版本）
 *    3. 工具（Tools）菜单设置：
 *       - Board:            ESP32C3 Dev Module
 *       - USB CDC On Boot:  Enabled       （SuperMini 查看串口必开）
 *       - Flash Mode:       DIO
 *       - Flash Size:       4MB (32Mb)
 *       - Partition Scheme: Huge APP (3MB No OTA/1MB SPIFFS) 或 Minimal SPIFFS
 *       - Port:             选择你的 ESP32-C3 COM 口
 *    4. 点击「上传」。如遇无法连接，请按住 BOOT(GPIO9) 点一下 RST 再松开 BOOT 重试。
 *
 *  【首次配网】
 *    上电后手机连接热点 CyberTank-C3（密码 12345678），浏览器打开 http://192.168.4.1
 *    连上家里 Wi-Fi 后，可访问 http://cybertank.local 或屏幕显示的 IP 远程控制。
 * ============================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <math.h>
#include <time.h>
#include <pgmspace.h>
#include <Preferences.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <ArduinoJson.h>

// ==================== config.h ====================
// ============================================================
// 1. 屏幕尺寸预设（只改这一行即可适配常见 ST7789 屏幕）
//    1 = 240x240 (1.3" / 1.54" 方屏，默认)
//    2 = 240x280 (1.69" 圆角屏)
//    3 = 240x320 (2.0" 竖屏)
//    4 = 135x240 (1.14" 窄屏)
// ============================================================
#define SCREEN_PRESET 1

#if SCREEN_PRESET == 1
  #define TFT_WIDTH     240
  #define TFT_HEIGHT    240
  #define TFT_ROTATION  0
#elif SCREEN_PRESET == 2
  #define TFT_WIDTH     240
  #define TFT_HEIGHT    280
  #define TFT_ROTATION  0
#elif SCREEN_PRESET == 3
  #define TFT_WIDTH     240
  #define TFT_HEIGHT    320
  #define TFT_ROTATION  0
#elif SCREEN_PRESET == 4
  #define TFT_WIDTH     135
  #define TFT_HEIGHT    240
  #define TFT_ROTATION  1   // 横屏 240x135 效果更好；如需竖屏改 0
#else
  #error "Invalid SCREEN_PRESET"
#endif

// 逻辑画布尺寸（横屏预设时自动对调）
#if (TFT_ROTATION == 1 || TFT_ROTATION == 3)
  #define TANK_W TFT_HEIGHT
  #define TANK_H TFT_WIDTH
#else
  #define TANK_W TFT_WIDTH
  #define TANK_H TFT_HEIGHT
#endif

// 若部分 1.3" 无 CS 脚模块颜色反相或偏移，可在此调整
#define TFT_INVERT_COLORS true

// SPI 速率（ST7789 一般稳定支持 40MHz；杜邦线较长花屏时降到 27000000）
#define TFT_SPI_FREQ 40000000

// ============================================================
// 2. ESP32-C3 SuperMini + 1.54寸 ST7789 接线定义
//    VCC -> 3V3   GND -> GND
//    SCL -> GPIO8 SDA -> GPIO10  RES -> GPIO2
//    DC  -> GPIO1 CS  -> GPIO4   BL  -> 3V3（常亮，软件调光）
//    注意：GPIO8 与板载蓝灯复用，刷屏时蓝灯可能微闪，属正常现象
// ============================================================
#define PIN_TFT_SCLK   8
#define PIN_TFT_MOSI   10
#define PIN_TFT_CS     4    // 若屏幕无 CS 引脚，改为 -1
#define PIN_TFT_DC     1
#define PIN_TFT_RST    2
#define PIN_TFT_BL     -1   // BL/BLK 已直连 3V3（设为 -1，自动启用软件调光）

// 交互按键
// GPIO9 为开发板自带 BOOT 按键：
//   长按 0.8s = 循环切换 4 个场景（鱼缸 -> 天气 -> 烟花孔明灯 -> 时钟）
//   短按 = 投喂 / 放烟花 / 刷天气 / 换主题
//   双击 = 敲缸惊吓 / 齐射烟花+孔明灯
#define PIN_BTN_MAIN   9
// 可选外接触摸/第二按键（如 TTP223 或轻触开关）
// 默认低电平触发；若用 TTP223 默认高电平输出，把 TOUCH_ACTIVE_HIGH 改为 1
#define PIN_BTN_TOUCH  3
#define TOUCH_ACTIVE_HIGH 0

// GPIO8 已用作 SPI SCK，板载状态灯禁用
#define PIN_STATUS_LED -1

// ============================================================
// 3. 渲染与性能配置
// ============================================================
#define BAND_HEIGHT        32     // 分带渲染高度（32px 仅占约 15KB RAM，零闪烁）
#define TARGET_FRAME_MS    33     // ~30 FPS
#define MAX_FISH           10
#define DEFAULT_FISH_COUNT 5
#define MAX_PELLETS        24
#define MAX_BUBBLES        26
#define MAX_PARTICLES      36
#define MAX_RAIN           30
#define MAX_KELP           7
#define MAX_RIPPLES        6

// ============================================================
// 4. Wi-Fi 与联网默认参数（也可在手机网页端随时修改并保存到 NVS）
// ============================================================
#define AP_SSID            "CyberTank-C3"
#define AP_PASSWORD        "12345678"
#define MDNS_HOSTNAME      "cybertank"
#define WIFI_CONNECT_TIMEOUT_MS 12000

// 默认天气坐标（上海，可在网页控制台修改为你的城市经纬度）
#define DEFAULT_LATITUDE   31.2304f
#define DEFAULT_LONGITUDE  121.4737f
#define DEFAULT_TZ_OFFSET  8      // UTC+8
#define WEATHER_REFRESH_MS (15UL * 60UL * 1000UL) // 每 15 分钟更新一次天气

// 按键时间参数
#define BTN_DEBOUNCE_MS    35
#define BTN_DOUBLE_MS      320
#define BTN_LONG_MS        800

// ==================== types.h ====================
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

struct CyberLabels {
  static inline const char* sceneName(SceneId s) {
  switch (s) {
    case SceneId::TANK:      return "TANK";
    case SceneId::WEATHER:   return "WEATHER";
    case SceneId::FIREWORKS: return "FIREWORKS";
    case SceneId::CLOCK:     return "CLOCK";
    default:                 return "TANK";
  }
}

  static inline const char* themeName(ThemeId t) {
  switch (t) {
    case ThemeId::CYBER:  return "CYBER";
    case ThemeId::TOKYO:  return "TOKYO";
    case ThemeId::MATRIX: return "MATRIX";
    case ThemeId::ABYSS:  return "ABYSS";
    case ThemeId::SUNSET: return "SUNSET";
    default:              return "CYBER";
  }
}

  static inline const char* weatherLabel(WeatherKind w) {
  switch (w) {
    case WeatherKind::CLEAR:  return "CLR";
    case WeatherKind::CLOUDY: return "CLD";
    case WeatherKind::RAIN:   return "RAIN";
    case WeatherKind::STORM:  return "STRM";
    case WeatherKind::SNOW:   return "SNOW";
    default:                  return "CLR";
  }
}

  static inline const char* weatherModeName(WeatherMode m) {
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
};


// ==================== web_ui.h ====================
static const char kWebUiHtml[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>CyberTank C3</title>
<style>
:root{--bg:#060b18;--card:#0c1528;--bd:#143852;--cy:#00f5ff;--pk:#ff2aa8;--am:#ffb830;--tx:#dff8ff;--dim:#6aa3b8;--ok:#3dff82}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
body{background:radial-gradient(circle at 50% 0%,#0f2242 0%,var(--bg) 62%);color:var(--tx);font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;padding:14px;min-height:100vh}
.wrap{max-width:440px;margin:0 auto;display:flex;flex-direction:column;gap:12px}
header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid var(--bd);padding-bottom:10px}
.logo{font-size:18px;font-weight:700;letter-spacing:1.5px;color:var(--cy);text-shadow:0 0 10px rgba(0,245,255,.45)}
.badge{font-size:11px;padding:3px 8px;border:1px solid var(--bd);border-radius:999px;color:var(--dim)}
.badge.ok{color:var(--ok);border-color:rgba(61,255,130,.35)}
.card{background:rgba(12,21,40,.92);border:1px solid var(--bd);border-radius:12px;padding:12px;box-shadow:0 0 20px rgba(0,0,0,.35)}
.sec{font-size:11px;color:var(--dim);letter-spacing:1px;margin-bottom:8px;text-transform:uppercase}
.stats{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;text-align:center}
.st{background:#081020;border:1px solid rgba(0,245,255,.15);border-radius:8px;padding:8px 4px}
.st b{display:block;font-size:15px;color:var(--cy)}
.st span{font-size:10px;color:var(--dim)}
.scenes{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}
.sbtn{font-size:12px;padding:10px 4px;border-radius:9px;border:1px solid var(--bd);background:#081020;color:var(--tx)}
.sbtn.on{border-color:var(--cy);background:var(--cy);color:#04101a;box-shadow:0 0 10px rgba(0,245,255,.4)}
.acts{display:grid;grid-template-columns:1fr 1fr;gap:8px}
button{font-family:inherit;font-size:13px;font-weight:700;border-radius:10px;padding:11px 8px;cursor:pointer;border:1px solid var(--cy);background:rgba(0,245,255,.1);color:var(--cy);transition:.15s}
button:active{transform:scale(.97);background:rgba(0,245,255,.25)}
button.pk{border-color:var(--pk);color:var(--pk);background:rgba(255,42,168,.1)}
button.am{border-color:var(--am);color:var(--am);background:rgba(255,184,48,.1)}
.themes{display:grid;grid-template-columns:repeat(5,1fr);gap:6px}
.tbtn{font-size:10px;padding:8px 2px;border-radius:8px;border:1px solid var(--bd);background:#081020;color:var(--dim)}
.tbtn.on{border-color:var(--cy);color:#04101a;background:var(--cy);box-shadow:0 0 10px rgba(0,245,255,.4)}
.row{display:flex;justify-content:space-between;align-items:center;gap:10px;margin:8px 0;font-size:13px}
input[type=range]{flex:1;accent-color:var(--cy)}
select,input[type=text],input[type=password],input[type=number]{width:100%;background:#081020;border:1px solid var(--bd);border-radius:8px;color:var(--tx);padding:8px 10px;font-family:inherit;font-size:13px}
.sw{display:flex;gap:10px}
.sw label{flex:1;display:flex;align-items:center;gap:6px;background:#081020;border:1px solid var(--bd);border-radius:8px;padding:8px 10px;font-size:12px;cursor:pointer}
.sw input{accent-color:var(--cy)}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:8px}
.save{width:100%;margin-top:10px;padding:10px}
.toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#071324;border:1px solid var(--cy);color:var(--cy);padding:7px 14px;border-radius:999px;font-size:12px;opacity:0;pointer-events:none;transition:.2s}
.toast.show{opacity:1}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="logo">CYBERTANK//C3</div>
    <div id="netBadge" class="badge">SYNC...</div>
  </header>

  <div class="card">
    <div class="stats">
      <div class="st"><b id="sTime">--:--</b><span>CLOCK</span></div>
      <div class="st"><b id="sWeather">CLR 24C</b><span>WEATHER</span></div>
      <div class="st"><b id="sHum">62%</b><span>HUMIDITY</span></div>
    </div>
  </div>

  <div class="card">
    <div class="sec">Scene Switcher</div>
    <div class="scenes" id="scenes">
      <button class="sbtn" data-s="0" onclick="setCfg({scene:0})">鲨鱼鱼缸</button>
      <button class="sbtn" data-s="1" onclick="setCfg({scene:1})">天气看板</button>
      <button class="sbtn" data-s="2" onclick="setCfg({scene:2})">烟花孔明灯</button>
      <button class="sbtn" data-s="3" onclick="setCfg({scene:3})">矩阵时钟</button>
    </div>
  </div>

  <div class="card">
    <div class="sec">Quick Actions</div>
    <div class="acts">
      <button onclick="act('feed')">+ 投喂 FEED</button>
      <button class="pk" onclick="act('knock')">! 敲缸 KNOCK</button>
      <button class="pk" onclick="act('firework')">* 放烟花 BURST</button>
      <button class="am" onclick="act('lantern')">^ 放孔明灯</button>
    </div>
  </div>

  <div class="card">
    <div class="sec">Neon Theme & Parameters</div>
    <div class="themes" id="themes">
      <button class="tbtn" data-t="0" onclick="setCfg({theme:0})">CYBER</button>
      <button class="tbtn" data-t="1" onclick="setCfg({theme:1})">TOKYO</button>
      <button class="tbtn" data-t="2" onclick="setCfg({theme:2})">MATRIX</button>
      <button class="tbtn" data-t="3" onclick="setCfg({theme:3})">ABYSS</button>
      <button class="tbtn" data-t="4" onclick="setCfg({theme:4})">SUNSET</button>
    </div>

    <div class="row" style="margin-top:14px">
      <span>鱼群 <b id="vFish">5</b></span>
      <input id="rFish" type="range" min="1" max="10" value="5" oninput="vFish.textContent=this.value" onchange="setCfg({fishCount:+this.value})">
    </div>
    <div class="row">
      <span>亮度 <b id="vBright">85</b>%</span>
      <input id="rBright" type="range" min="10" max="100" value="85" oninput="vBright.textContent=this.value" onchange="setCfg({brightness:+this.value})">
    </div>
    <div class="row">
      <span>天气特效</span>
      <select id="selW" style="max-width:170px" onchange="setCfg({weatherMode:+this.value})">
        <option value="0">自动联动 (Open-Meteo)</option>
        <option value="1">晴朗 Clear</option>
        <option value="2">多云 Cloudy</option>
        <option value="3">赛博细雨 Rain</option>
        <option value="4">雷暴 Storm</option>
        <option value="5">飘雪 Snow</option>
      </select>
    </div>
    <div class="sw" style="margin-top:10px">
      <label><input id="cHud" type="checkbox" onchange="setCfg({showHud:this.checked})"> HUD 叠加</label>
      <label><input id="cGlitch" type="checkbox" onchange="setCfg({glitchFx:this.checked})"> Glitch 故障</label>
    </div>
  </div>

  <div class="card">
    <div class="sec">Wi-Fi & Weather Location</div>
    <div style="display:flex;flex-direction:column;gap:8px">
      <input id="nSsid" type="text" placeholder="Wi-Fi SSID">
      <input id="nPass" type="password" placeholder="Wi-Fi 密码（留空则保持不变）">
    </div>
    <div class="grid2">
      <input id="nLat" type="number" step="0.0001" placeholder="纬度 Lat">
      <input id="nLon" type="number" step="0.0001" placeholder="经度 Lon">
    </div>
    <div class="row">
      <span>时区偏移 (UTC)</span>
      <input id="nTz" type="number" min="-12" max="14" style="max-width:90px">
    </div>
    <button class="save" onclick="saveNet()">保存并重连</button>
    <div id="ipHint" style="font-size:11px;color:var(--dim);margin-top:8px;text-align:center"></div>
  </div>
</div>
<div id="toast" class="toast">OK</div>

<script>
const $=id=>document.getElementById(id);
let netDirty=false;
function toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');clearTimeout(t._h);t._h=setTimeout(()=>t.classList.remove('show'),1800)}
function applyState(s){
  $('sTime').textContent=s.time||'--:--';
  $('sWeather').textContent=`${s.weather} ${Math.round(s.temp)}C`;
  $('sHum').textContent=`${Math.round(s.humidity||0)}%`;
  const b=$('netBadge');
  b.textContent=s.wifiConnected?'WIFI OK':(s.apActive?'AP MODE':'OFFLINE');
  b.className='badge'+(s.wifiConnected?' ok':'');
  $('ipHint').textContent=`IP: ${s.ip}  |  FEED: ${s.feedCount}  |  FW: ${s.launchCount||0}`;
  document.querySelectorAll('.sbtn').forEach(el=>el.classList.toggle('on',+el.dataset.s===s.scene));
  document.querySelectorAll('.tbtn').forEach(el=>el.classList.toggle('on',+el.dataset.t===s.theme));
  $('rFish').value=s.fishCount;$('vFish').textContent=s.fishCount;
  $('rBright').value=s.brightness;$('vBright').textContent=s.brightness;
  $('selW').value=s.weatherMode;
  $('cHud').checked=!!s.showHud;
  $('cGlitch').checked=!!s.glitchFx;
  if(!netDirty){
    $('nSsid').value=s.ssid||'';
    $('nLat').value=s.lat;$('nLon').value=s.lon;$('nTz').value=s.tz;
  }
}
async function poll(){try{const r=await fetch('/api/state');applyState(await r.json())}catch(e){}}
async function act(cmd){
  const labels={feed:'已投喂霓虹饲料',knock:'咚！敲击玻璃',firework:'烟花升空！',lantern:'孔明灯已放飞'};
  try{
    const r=await fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({cmd})});
    applyState(await r.json());
    toast(labels[cmd]||'OK');
  }catch(e){toast('请求失败')}
}
async function setCfg(patch){
  try{
    const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(patch)});
    applyState(await r.json());
    toast('已切换并保存');
  }catch(e){toast('保存失败')}
}
async function saveNet(){
  const body={ssid:$('nSsid').value.trim(),pass:$('nPass').value,lat:+$('nLat').value,lon:+$('nLon').value,tz:+$('nTz').value};
  try{
    const r=await fetch('/api/network',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
    const j=await r.json();
    netDirty=false;$('nPass').value='';
    toast(j.msg||'已保存，正在重连');
  }catch(e){toast('网络配置失败')}
}
['nSsid','nPass','nLat','nLon','nTz'].forEach(id=>$(id).addEventListener('input',()=>netDirty=true));
poll();setInterval(poll,4000);
</script>
</body>
</html>)rawliteral";

// ==================== storage.h ====================
class StorageManager {
public:
  void load(AppConfig& cfg);
  void save(const AppConfig& cfg);
};

// ==================== tank_engine.h ====================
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

// ==================== tank_renderer.h ====================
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

// ==================== net_manager.h ====================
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

// ==================== storage.cpp ====================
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

// ==================== tank_engine.cpp ====================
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

// ==================== tank_renderer.cpp ====================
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
      snprintf(wBuf, sizeof(wBuf), "%s %dC", CyberLabels::weatherLabel(weather), static_cast<int>(roundf(status.tempC)));
    } else {
      snprintf(wBuf, sizeof(wBuf), "%s", CyberLabels::weatherLabel(weather));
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
  _band->print(CyberLabels::weatherLabel(weather));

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
           kDays[status.wday % 7], CyberLabels::weatherLabel(weather), static_cast<int>(roundf(status.tempC)));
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

// ==================== net_manager.cpp ====================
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
                    _status.wmoCode, CyberLabels::weatherLabel(_status.apiWeather));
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
  doc["weather"] = CyberLabels::weatherLabel(w);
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

// ==================== main.cpp ====================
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
  Serial.printf("[UI] Theme -> %s\n", CyberLabels::themeName(gConfig.theme));
}

static void cycleScene() {
  uint8_t next = (static_cast<uint8_t>(gConfig.scene) + 1) % static_cast<uint8_t>(SceneId::COUNT);
  gConfig.scene = static_cast<SceneId>(next);
  gEngine.triggerGlitch(0.22f);
  if (gConfig.scene == SceneId::FIREWORKS) {
    gEngine.launchFirework(2, gStatus);
  }
  gStorage.save(gConfig);
  Serial.printf("[UI] Scene -> %s\n", CyberLabels::sceneName(gConfig.scene));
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
