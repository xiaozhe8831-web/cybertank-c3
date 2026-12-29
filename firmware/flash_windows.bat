@echo off
chcp 65001 >nul
echo =========================================
echo   CyberTank C3 一键烧录脚本 (Windows)
echo =========================================
set /p PORT=请输入 ESP32-C3 串口号 (例如 COM5): 
if "%PORT%"=="" (
  echo 未输入串口号，已退出。
  pause
  exit /b 1
)
echo 正在烧录 CyberTank-C3-merged-0x0.bin 到 %PORT% ...
esptool --chip esp32c3 --port %PORT% --baud 460800 write_flash -z 0x0 CyberTank-C3-merged-0x0.bin
if errorlevel 1 (
  echo.
  echo 尝试兼容旧版 python -m esptool ...
  python -m esptool --chip esp32c3 --port %PORT% --baud 460800 write_flash -z 0x0 CyberTank-C3-merged-0x0.bin
)
echo.
echo 完成！如果板子没反应，请按一下 RST 复位键。
pause
