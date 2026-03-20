# 从零开始的 ESP32 开发教程

以 Waveshare ESP32-S3-LCD-3.16 开发板为例，从环境搭建到实际项目。

---

## 目录

1. [理解硬件](#1-理解硬件)
2. [搭建开发环境](#2-搭建开发环境)
3. [第一个项目：编译烧录官方示例](#3-第一个项目编译烧录官方示例)
4. [ESP-IDF 项目结构详解](#4-esp-idf-项目结构详解)
5. [案例一：终端显示屏（WiFi + LCD + TCP）](#5-案例一终端显示屏)
6. [案例二：SD 卡图片查看器（SD + LCD + SJPG）](#6-案例二sd-卡图片查看器)
7. [常见问题与调试技巧](#7-常见问题与调试技巧)

---

## 1. 理解硬件

### 1.1 ESP32-S3 芯片

- 双核 Xtensa LX7, 240MHz
- 内置 WiFi 2.4GHz + BLE 5.0
- 只支持 2.4GHz WiFi（不支持 5GHz）
- 通过 USB-Serial/JTAG 接口烧录和调试

### 1.2 本开发板硬件资源

| 外设 | 引脚 | 说明 |
|------|------|------|
| LCD (ST7701) | SPI: CS=GPIO0, SCK=GPIO2, SDO=GPIO1 | 3线SPI发送初始化命令 |
| LCD RGB 数据 | 16个GPIO (见 user_config.h) | 并行 RGB565 像素数据 |
| LCD 控制 | DE=40, PCLK=41, VSYNC=39, HSYNC=38, RST=16 | RGB 时序信号 |
| LCD 背光 | GPIO6 (PWM) | LEDC PWM 控制亮度 |
| SD 卡 | CLK=GPIO1, CMD=GPIO2, D0=GPIO42 | 1-bit SDMMC 模式 |
| PSRAM | 8MB Octal SPI | 用于帧缓冲、大数据 |
| Flash | 16MB | 存储固件 |

### 1.3 引脚复用

**重要概念**：LCD SPI 初始化引脚（GPIO1, GPIO2）与 SD 卡引脚共用。解决方法：
1. 先初始化 LCD（通过 SPI 发送 ST7701 命令序列）
2. LCD 初始化完成后，RGB 接口接管显示，SPI 引脚空闲
3. 然后初始化 SD 卡，复用 GPIO1 和 GPIO2

这就是为什么代码中 LCD 初始化**必须在** SD 卡之前。

---

## 2. 搭建开发环境

### 2.1 安装 ESP-IDF（通过 EIM）

```bash
# 安装 EIM
echo "deb [trusted=yes arch=amd64] https://dl.espressif.com/dl/eim/apt/ stable main" | \
    sudo tee /etc/apt/sources.list.d/espressif.list
sudo apt update
sudo apt install eim

# 系统依赖
sudo apt install python3-pip python3-venv

# 安装 ESP-IDF（推荐使用代理 + GitHub 源避免网络问题）
export https_proxy=http://127.0.0.1:7897
export http_proxy=http://127.0.0.1:7897
eim install --idf-mirror https://github.com -t esp32s3 -i v5.5.3
```

### 2.2 两个关键脚本

| 脚本 | 作用 | 何时运行 |
|------|------|----------|
| `install.sh` | 下载工具链、创建 Python 虚拟环境 | 安装时运行一次（EIM 自动执行） |
| `export.sh` | 设置 PATH、激活环境变量 | **每次开新终端都要 source** |

```bash
# 每次开发前执行
source ~/.espressif/v5.5.3/esp-idf/export.sh
```

### 2.3 验证安装

```bash
idf.py --version
xtensa-esp32s3-elf-gcc --version
```

---

## 3. 第一个项目：编译烧录官方示例

```bash
# 进入官方 WiFi AP 示例
cd ESP32-S3-LCD-3.16-Demo/ESP-IDF/05_WIFI_AP

# 编译（首次较慢，约2-5分钟）
idf.py build

# 烧录到设备
idf.py -p /dev/ttyACM0 flash

# 查看串口日志（Ctrl+] 退出）
idf.py -p /dev/ttyACM0 monitor

# 一条龙
idf.py -p /dev/ttyACM0 flash monitor
```

如果 `sdkconfig.defaults` 中已有 `CONFIG_IDF_TARGET="esp32s3"`，则不需要手动 `set-target`。

---

## 4. ESP-IDF 项目结构详解

```
my_project/
├── CMakeLists.txt          # 顶层 CMake，声明项目名
├── sdkconfig.defaults      # 默认配置（提交到 git）
├── sdkconfig               # 实际配置（不提交，自动生成）
├── partitions.csv          # 分区表（定义 Flash 布局）
├── main/
│   ├── CMakeLists.txt      # 注册源文件和依赖
│   ├── idf_component.yml   # 第三方组件依赖（类似 package.json）
│   ├── main.c              # app_main() 入口
│   └── user_config.h       # 硬件引脚定义
├── components/             # 本地组件（可复用模块）
│   └── lcd_bl_pwm_bsp/    # 例：背光控制组件
└── managed_components/     # 自动下载的第三方组件（不提交）
```

### 4.1 关键文件解释

**CMakeLists.txt (顶层)**
```cmake
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(my_project)
```

**main/CMakeLists.txt**
```cmake
# 注册哪些 .c 文件要编译，以及头文件搜索路径
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS ".")
```

**main/idf_component.yml**
```yaml
# 声明第三方组件依赖，编译时自动下载
dependencies:
  espressif/esp_lcd_st7701: "^1.1.0"
  lvgl/lvgl: "^8.3.11"
```

**sdkconfig.defaults**
```ini
# 项目配置的"种子"，idf.py build 时会据此生成完整 sdkconfig
CONFIG_IDF_TARGET="esp32s3"
CONFIG_SPIRAM=y              # 启用 PSRAM
CONFIG_FREERTOS_HZ=1000      # FreeRTOS 时钟频率
```

**partitions.csv**
```csv
# 定义 Flash 分区布局
# Name,   Type, SubType, Offset, Size
nvs,      data, nvs,     ,       0x6000,
phy_init, data, phy,     ,       0x1000,
factory,  app,  factory, ,       8M,
```

### 4.2 构建流程

```
sdkconfig.defaults → sdkconfig → CMake 配置 → Ninja 编译 → .bin 固件 → esptool 烧录
```

1. `idf.py build` 根据 sdkconfig.defaults 生成 sdkconfig
2. CMake 解析项目结构，找到所有组件
3. idf_component.yml 中的依赖自动下载到 managed_components/
4. Ninja 编译所有源文件，链接生成 .elf
5. esptool 转换为 .bin 并烧录到 Flash

---

## 5. 案例一：终端显示屏

**目标**：PC 通过 WiFi 发送终端文本，ESP32 显示在 LCD 上。

### 5.1 架构

```
PC: free -h | nc -q1 <IP> 3333  →  ESP32 WiFi STA  →  TCP Server  →  LVGL Label  →  LCD
```

### 5.2 核心模块

#### LCD 初始化（3 步）

```c
// 第1步：通过 3-wire SPI 发送 ST7701 初始化命令序列
esp_lcd_new_panel_io_3wire_spi(&io_config, &io_handle);

// 第2步：配置 RGB 并行接口（16位数据线 + 时序信号）
esp_lcd_new_panel_st7701(io_handle, &panel_config, &panel);

// 第3步：复位并初始化
esp_lcd_panel_reset(panel);
esp_lcd_panel_init(panel);
```

LCD 初始化后，像素数据通过 RGB 并行接口实时刷新，SPI 引脚不再使用。

#### LVGL 图形库

LVGL 是嵌入式 GUI 库，核心概念：

```c
// 1. 分配帧缓冲（在 PSRAM 中，因为内部 RAM 不够）
lv_color_t *buf = heap_caps_malloc(W * H * 2, MALLOC_CAP_SPIRAM);

// 2. 注册显示驱动
lv_disp_drv_t drv;
drv.flush_cb = my_flush;  // 你提供的"刷屏"回调
drv.hor_res = 320;
drv.ver_res = 820;

// 3. 创建 UI 控件
lv_obj_t *label = lv_label_create(lv_scr_act());
lv_label_set_text(label, "Hello");

// 4. LVGL 任务：必须定期调用 lv_timer_handler()
// 通常放在一个 FreeRTOS 任务中
```

**线程安全**：LVGL 不是线程安全的。任何 UI 操作都必须加锁：
```c
if (lvgl_lock(-1)) {
    lv_label_set_text(label, "new text");
    lvgl_unlock();
}
```

**软件旋转**：320x820 竖屏可旋转 90° 变成 820x320 横屏：
```c
disp_drv.sw_rotate = 1;
disp_drv.rotated = LV_DISP_ROT_90;
```

#### WiFi STA 模式

```c
// 1. 初始化底层
nvs_flash_init();        // NVS 存储（WiFi 配置需要）
esp_netif_init();        // TCP/IP 协议栈
esp_event_loop_create_default();
esp_netif_create_default_wifi_sta();

// 2. 配置并启动
wifi_config_t cfg = { .sta = { .ssid = "MyWiFi", .password = "pass" } };
esp_wifi_set_mode(WIFI_MODE_STA);
esp_wifi_set_config(WIFI_IF_STA, &cfg);
esp_wifi_start();  // 触发 WIFI_EVENT_STA_START → 自动调用 esp_wifi_connect()

// 3. 通过事件回调获取 IP
// IP_EVENT_STA_GOT_IP → 可以开始网络通信了
```

#### TCP Server

```c
int sock = socket(AF_INET, SOCK_STREAM, 0);
bind(sock, ...);
listen(sock, 1);
// 循环 accept → recv → 更新屏幕
int client = accept(sock, ...);
recv(client, buf, sizeof(buf), 0);
terminal_update_text(buf);
close(client);
```

**关键细节**：设置 `SO_RCVTIMEO` 超时，否则 `recv` 会永远阻塞等待数据。

### 5.3 自定义中文字体

LVGL 内置字体不含中文。生成自定义字体的流程：

```bash
# 1. 安装工具
npm install -g lv_font_conv

# 2. 准备字体文件（TTC 需先提取为 TTF）
python3 -c "
from fontTools.ttLib import TTCollection
ttc = TTCollection('NotoSansCJK-Regular.ttc')
ttc[7].save('NotoSansMonoCJKSC.ttf')  # index 7 = Mono CJK SC
"

# 3. 生成 LVGL 字体（ASCII + 全角 + GB2312 常用字）
lv_font_conv \
  --font NotoSansMonoCJKSC.ttf --bpp 4 --size 20 \
  --no-compress --format lvgl --output font_terminal_20.c \
  --range 0x20-0x7E --range 0x3000-0x303F --range 0xFF00-0xFFEF \
  --symbols "$(cat gb2312_chars.txt)" \
  --lv-include "lvgl.h"

# 4. 在代码中使用
# CMakeLists.txt 加入源文件，代码中 LV_FONT_DECLARE 后使用
```

---

## 6. 案例二：SD 卡图片查看器

**目标**：从 SD 卡读取图片并全屏显示。

### 6.1 架构

```
SD 卡 → SDMMC 驱动 → FAT 文件系统 → LVGL FS 驱动 → SJPG 解码器 → LCD
```

### 6.2 SJPG 格式

LVGL 不直接支持标准 JPEG（ROM 版 tjpgd 太老，不支持很多格式）。需要使用 LVGL 专属的 SJPG（Split JPEG）格式：

```bash
# 转换工具在 LVGL 源码中
python3 managed_components/lvgl__lvgl/scripts/jpg_to_sjpg.py input.jpg
# 输出：input.sjpg + input.c
```

如果原图是 PNG/RGBA，先转 JPG：
```python
from PIL import Image
Image.open("input.png").convert("RGB").save("input.jpg", quality=90)
```

### 6.3 LVGL 文件系统驱动

LVGL 有自己的文件系统抽象层，需要注册驱动来桥接 POSIX 文件 API：

```c
static lv_fs_drv_t drv;
lv_fs_drv_init(&drv);
drv.letter = 'S';              // 驱动器号
drv.open_cb = my_open;         // → fopen()
drv.read_cb = my_read;         // → fread()
drv.seek_cb = my_seek;         // → fseek()
drv.tell_cb = my_tell;         // → ftell()
drv.close_cb = my_close;       // → fclose()
lv_fs_drv_register(&drv);

// 使用时带驱动器前缀：
lv_img_set_src(img, "S:/sdcard/photo.sjpg");
```

### 6.4 SD 卡注意事项

**FAT 长文件名**：默认只支持 8.3 短名（`GLADII~1.SJP`）。必须在 sdkconfig 中启用：
```ini
CONFIG_FATFS_LFN_HEAP=y
CONFIG_FATFS_MAX_LFN=255
```

**引脚复用**：LCD 初始化必须在 SD 卡之前（见 1.3 节）。

---

## 7. 常见问题与调试技巧

### 7.1 串口日志

```bash
# 方法1：idf.py monitor（需要 TTY）
idf.py -p /dev/ttyACM0 monitor

# 方法2：直接读串口（无需 TTY，适合脚本/远程）
stty -F /dev/ttyACM0 115200 raw -echo && cat /dev/ttyACM0

# 方法3：复位设备后立刻读
python -m esptool --chip esp32s3 -p /dev/ttyACM0 run
stty -F /dev/ttyACM0 115200 raw -echo && timeout 10 cat /dev/ttyACM0
```

### 7.2 常见错误

| 错误 | 原因 | 解决 |
|------|------|------|
| `ensurepip is disabled` | Debian 禁用了 ensurepip | `apt install python3-pip python3-venv` |
| `Git submodule failed` | 网络问题 | 设代理或用 `--idf-mirror https://github.com` |
| `app partition too small` | 固件超出分区大小 | 增大 partitions.csv 中 factory 分区 |
| `JPEG prepare failed: 8` | ROM tjpgd 不支持此 JPEG 格式 | 转为 SJPG 格式 |
| 文件名变成 `GLADII~1.SJP` | FAT 未启用长文件名 | `CONFIG_FATFS_LFN_HEAP=y` |
| `sdkconfig.defaults 不生效` | 旧 sdkconfig 覆盖了 defaults | 删除 sdkconfig 和 build/ 重新编译 |

### 7.3 .gitignore 模板

```
build/
sdkconfig
sdkconfig.old
managed_components/
dependencies.lock
```

`managed_components/` 和 `dependencies.lock` 是自动生成的，不提交。`idf_component.yml` 声明依赖，编译时自动下载。

### 7.4 调试思路

1. **看串口日志**：`ESP_LOGI/W/E` 是你最好的朋友
2. **缩小范围**：先用嵌入式数据（C array）验证管线，再处理文件读取
3. **检查引脚**：引脚冲突是嵌入式最常见的坑
4. **检查内存**：大缓冲区必须分配在 PSRAM（`MALLOC_CAP_SPIRAM`）
5. **检查配置**：`sdkconfig.defaults` 改了之后必须删 sdkconfig 重新生成

---

## 附：项目仓库结构

```
https://github.com/Must77/esp32start
├── main branch              → Terminal Display（WiFi 终端显示屏）
├── feature/image-viewer     → SD 卡 SJPG 图片查看器
└── vendor-demos             → Waveshare 官方 9 个 ESP-IDF 示例
```
