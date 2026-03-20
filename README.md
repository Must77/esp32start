# ESP32-S3 Terminal Display

将 PC 终端输出实时显示在 ESP32-S3 开发板的 3.16 英寸 LCD 屏幕上。

## 硬件

- **开发板**: Waveshare ESP32-S3-LCD-3.16 (ESP32-S3 QFN56, 8MB PSRAM, 16MB Flash)
- **显示屏**: ST7701 RGB-LCD, 320×820, 旋转 90° 后以 820×320 横屏显示
- **连接方式**: WiFi (2.4GHz)

## 工作原理

```
PC                              ESP32-S3
命令输出 ---> WiFi TCP:3333 ---> LCD 渲染
```

ESP32 连接 WiFi 后启动 TCP 服务器（端口 3333），接收文本并用等宽中文字体渲染到屏幕上。

## 使用方法

### 编译烧录

```bash
source ~/.espressif/v5.5.3/esp-idf/export.sh
cd esp32-terminal-display
idf.py build
idf.py -p /dev/ttyACM0 flash
```

### 配置 WiFi

编辑 `main/user_config.h` 中的 `WIFI_SSID` 和 `WIFI_PASSWORD`。

### 发送数据

```bash
# 单次发送
free -h | nc -q 1 <ESP32_IP> 3333

# 每 5 秒刷新
while true; do free -h | nc -q 1 <ESP32_IP> 3333; sleep 5; done

# 任意命令
top -bn1 | head -20 | nc -q 1 <ESP32_IP> 3333
df -h | nc -q 1 <ESP32_IP> 3333
```

ESP32 的 IP 地址会显示在屏幕顶部状态栏。

## 字体

使用 Noto Sans Mono CJK SC 20px，包含:
- ASCII (0x20-0x7E)
- 中日韩标点 (0x3000-0x303F)
- 全角字符 (0xFF00-0xFFEF)
- GB2312 一级汉字 (3755 字)

通过 `lv_font_conv` 生成，覆盖 99%+ 日常中文显示需求。

## 分支说明

| 分支 | 内容 |
|------|------|
| `main` | Terminal Display 项目 |
| `vendor-demos` | Waveshare 官方 ESP-IDF 示例程序 |

## 依赖

- ESP-IDF v5.5.3
- LVGL v8 (通过 idf_component.yml 自动下载)
- espressif/esp_lcd_st7701
- espressif/esp_lcd_panel_io_additions
