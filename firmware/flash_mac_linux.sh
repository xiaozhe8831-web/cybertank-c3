#!/usr/bin/env bash
set -e
echo "========================================="
echo "  CyberTank C3 一键烧录脚本 (macOS/Linux)"
echo "========================================="
PORT="${1:-}"
if [ -z "$PORT" ]; then
  read -rp "请输入 ESP32-C3 串口路径 (例如 /dev/ttyACM0 或 /dev/cu.usbmodem1101): " PORT
fi
if command -v esptool >/dev/null 2>&1; then
  TOOL=(esptool)
elif command -v esptool.py >/dev/null 2>&1; then
  TOOL=(esptool.py)
else
  TOOL=(python3 -m esptool)
fi
"${TOOL[@]}" --chip esp32c3 --port "$PORT" --baud 460800 write_flash -z 0x0 CyberTank-C3-merged-0x0.bin
echo "烧录完成！请按一下开发板 RST 复位键。"
