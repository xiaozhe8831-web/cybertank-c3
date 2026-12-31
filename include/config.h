#pragma once

#include <Arduino.h>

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
