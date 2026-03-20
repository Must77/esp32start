#ifndef USER_CONFIG_H
#define USER_CONFIG_H

// WiFi credentials
#define WIFI_SSID     "Xiaomi_6880_24G"
#define WIFI_PASSWORD "xiaomi6880"

// TCP server port
#define TCP_SERVER_PORT 3333

// LCD resolution
#define LCD_H_RES 320
#define LCD_V_RES 820

// SPI pins (for ST7701 init commands)
#define LCD_IO_SPI_CS      (gpio_num_t)0
#define LCD_IO_SPI_SCK     (gpio_num_t)2
#define LCD_IO_SPI_SDO     (gpio_num_t)1

// RGB interface pins
#define LCD_IO_RGB_DE      (gpio_num_t)40
#define LCD_IO_RGB_PCLK    (gpio_num_t)41
#define LCD_IO_RGB_VSYNC   (gpio_num_t)39
#define LCD_IO_RGB_HSYNC   (gpio_num_t)38
#define LCD_IO_RGB_RESET   (gpio_num_t)16

#define LCD_IO_RGB_R0      (gpio_num_t)17
#define LCD_IO_RGB_R1      (gpio_num_t)46
#define LCD_IO_RGB_R2      (gpio_num_t)3
#define LCD_IO_RGB_R3      (gpio_num_t)8
#define LCD_IO_RGB_R4      (gpio_num_t)18

#define LCD_IO_RGB_G0      (gpio_num_t)14
#define LCD_IO_RGB_G1      (gpio_num_t)13
#define LCD_IO_RGB_G2      (gpio_num_t)12
#define LCD_IO_RGB_G3      (gpio_num_t)11
#define LCD_IO_RGB_G4      (gpio_num_t)10
#define LCD_IO_RGB_G5      (gpio_num_t)9

#define LCD_IO_RGB_B0      (gpio_num_t)21
#define LCD_IO_RGB_B1      (gpio_num_t)5
#define LCD_IO_RGB_B2      (gpio_num_t)45
#define LCD_IO_RGB_B3      (gpio_num_t)48
#define LCD_IO_RGB_B4      (gpio_num_t)47

// SD card pins (shared with LCD SPI: GPIO1=CLK, GPIO2=CMD)
#define SDMMC_CLK_PIN   (gpio_num_t)1
#define SDMMC_CMD_PIN   (gpio_num_t)2
#define SDMMC_D0_PIN    (gpio_num_t)42

// LVGL task config
#define LVGL_TICK_PERIOD_MS    2
#define LVGL_TASK_MAX_DELAY_MS 500
#define LVGL_TASK_MIN_DELAY_MS 1
#define LVGL_TASK_STACK_SIZE   (8 * 1024)
#define LVGL_TASK_PRIORITY     5

#endif
