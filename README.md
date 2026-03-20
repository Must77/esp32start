# Waveshare ESP32-S3-LCD-3.16 官方示例

Waveshare ESP32-S3-LCD-3.16 开发板官方 ESP-IDF 示例程序。

## 示例列表

| 编号 | 项目 | 说明 |
|------|------|------|
| 01 | ADC_Test | ADC 采样测试 |
| 02 | I2C_PCF85063 | I2C RTC 时钟芯片 |
| 03 | I2C_QMI8658 | I2C 六轴 IMU 传感器 |
| 04 | SD_Card | SD 卡读写 |
| 05 | WIFI_AP | WiFi 热点模式 |
| 06 | WIFI_STA | WiFi 站点模式 |
| 07 | LVGL_V8_Test | LVGL v8 GUI 演示 |
| 08 | LVGL_V9_Test | LVGL v9 GUI 演示 |
| 09 | FactoryProgram | 出厂综合程序 (WiFi + BLE + LCD) |

## 硬件

- ESP32-S3 (QFN56), 8MB PSRAM, 16MB Flash
- 3.16" ST7701 RGB-LCD (320×820)
- Backlight PWM: GPIO6

## 编译

```bash
source ~/.espressif/v5.5.3/esp-idf/export.sh
cd 05_WIFI_AP  # 任选一个示例
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

## 分支说明

| 分支 | 内容 |
|------|------|
| `main` | Terminal Display 项目 |
| `vendor-demos` | 本分支 - 官方示例 |
