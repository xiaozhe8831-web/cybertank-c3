# ESP32-C3 赛博鱼缸 (CyberTank C3)

基于 **ESP32-C3** + **ST7789 彩色 SPI 屏** 的四场景赛博桌面终端：

1. **鲨鱼鱼缸**：赛博鲨鱼领衔 + 4 种骨骼拟真鱼（6 节点 S 曲线游动、俯仰倾角、2.5D 平滑转身、景深分层、小鱼避让鲨鱼）+ 投喂/敲缸 + 实时天气雨雪闪电
2. **天气看板**：动态天气图标、大号温度、湿度/风速进度条（Open-Meteo 免 API Key）+ NTP 时钟与经纬度
3. **烟花孔明灯**：赛博城市剪影 + 水面倒影 + 菊花/圆环/垂柳 3 种霓虹烟花 + 暖光孔明灯
4. **矩阵时钟**：数字雨背景 + 大号 `HH:MM` 时钟 + 日期星期 + 秒数进度条 + 动态频谱柱

内置手机网页控制台与 NVS 掉电保存，**单固件即刷即用**，无需上传 SPIFFS/LittleFS。

---

## 一、直接下载烧录（免编译）

点击直接下载（已编译验证，零警告）：
- [**CyberTank-C3-merged-0x0.bin**](https://github.com/xiaozhe8831-web/cybertank-c3/raw/main/firmware/CyberTank-C3-merged-0x0.bin)（1.4 MB）— **单文件合并固件，直接烧录到 `0x0`**
- [**CyberTank-C3-Firmware.zip**](https://github.com/xiaozhe8831-web/cybertank-c3/raw/main/firmware/CyberTank-C3-Firmware.zip)（1.7 MB）— 含合并固件、分离固件（`split_bins/`）、Windows/macOS/Linux 一键烧录脚本与中文烧录说明

### 推荐烧录方式
1. **浏览器免安装烧录**：Chrome / Edge 打开 https://espressif.github.io/esptool-js/ ，连接 ESP32-C3，地址填 `0x0`，选择 `CyberTank-C3-merged-0x0.bin` 点击 `Program`。
2. **命令行烧录**：
   ```bash
   esptool --chip esp32c3 --port <你的串口> --baud 460800 write_flash -z 0x0 CyberTank-C3-merged-0x0.bin
   ```

---

## 二、默认接线（ESP32-C3 SuperMini / DevKitM-1 + ST7789）

| ST7789 引脚 | ESP32-C3 引脚 | 说明 |
|---|---|---|
| VCC | `3V3` | **请接 3.3V，切勿接 5V** |
| GND | `GND` | 共地 |
| SCL / SCK | `GPIO4` | SPI 时钟 |
| SDA / MOSI | `GPIO6` | SPI 数据 |
| RES / RST | `GPIO10` | 屏幕复位 |
| DC / RS | `GPIO5` | 数据/命令 |
| CS | `GPIO7` | 片选（无 CS 脚在 `include/config.h` 改为 `-1`） |
| BLK / BL | `GPIO1` | 背光 PWM 调光（也可直连 3V3） |

---

## 三、按键交互（板载 `BOOT` = `GPIO9`）

| 操作 | 效果 |
|---|---|
| **长按 0.8s** | 循环切换 4 个场景（`鲨鱼鱼缸 → 天气看板 → 烟花孔明灯 → 矩阵时钟`） |
| **短按** | 鱼缸=投喂 · 烟花灯=放烟花 · 天气=刷新天气 · 时钟=切换主题 |
| **双击** | 鱼缸=敲缸惊吓 · 烟花灯=齐射烟花+放飞孔明灯 · 其他=Glitch+切主题 |

可选外接触摸/副键：`GPIO3`（TTP223 高电平触发时把 `include/config.h` 的 `TOUCH_ACTIVE_HIGH` 改为 `1`）。

---

## 四、首次配网与手机网页控制

1. 首次上电手机连接热点 **`CyberTank-C3`**（密码 **`12345678`**）。
2. 浏览器访问 **`http://192.168.4.1`**。
3. 可直接切换 4 个场景、5 套霓虹主题、投喂/敲缸、放烟花/放孔明灯、调整鱼群数量/亮度/天气特效。
4. 底部填入家里 Wi-Fi 与城市经纬度保存重连，联网后同局域网访问 **`http://cybertank.local`** 或屏幕显示 IP 即可控制。

---

## 五、自行编译 (PlatformIO)

打开 `include/config.h` 可修改 `SCREEN_PRESET` 适配不同 ST7789 屏幕：
- `1` = 240×240（1.3" / 1.54" 方屏，默认）
- `2` = 240×280（1.69" 圆角屏）
- `3` = 240×320（2.0" 竖屏）
- `4` = 135×240（1.14" 窄屏，默认横屏 240×135）

```bash
pio run
pio run -t upload
pio device monitor -b 115200
```
