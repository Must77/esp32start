#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_lcd_st7701.h"
#include "esp_lcd_panel_io_additions.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "lwip/sockets.h"
#include "driver/gpio.h"
#include "lvgl.h"
#include "user_config.h"
#include "lcd_bl_pwm_bsp.h"

static const char *TAG = "terminal";

static SemaphoreHandle_t lvgl_mux = NULL;
static lv_obj_t *terminal_label = NULL;
static char terminal_buf[4096];
static char ip_addr_str[20] = "...";

// ============================================================
// ST7701 LCD init commands (from vendor demo)
// ============================================================
static const st7701_lcd_init_cmd_t lcd_init_cmds[] = {
    {0xFF, (uint8_t[]){0x77,0x01,0x00,0x00,0x13}, 5, 0},
    {0xEF, (uint8_t[]){0x08}, 1, 0},
    {0xFF, (uint8_t[]){0x77,0x01,0x00,0x00,0x10}, 5, 0},
    {0xC0, (uint8_t[]){0xE5,0x02}, 2, 0},
    {0xC1, (uint8_t[]){0x15,0x0A}, 2, 0},
    {0xC2, (uint8_t[]){0x07,0x02}, 2, 0},
    {0xCC, (uint8_t[]){0x10}, 1, 0},
    {0xB0, (uint8_t[]){0x00,0x08,0x51,0x0D,0xCE,0x06,0x00,0x08,0x08,0x24,0x05,0xD0,0x0F,0x6F,0x36,0x1F}, 16, 0},
    {0xB1, (uint8_t[]){0x00,0x10,0x4F,0x0C,0x11,0x05,0x00,0x07,0x07,0x18,0x02,0xD3,0x11,0x6E,0x34,0x1F}, 16, 0},
    {0xFF, (uint8_t[]){0x77,0x01,0x00,0x00,0x11}, 5, 0},
    {0xB0, (uint8_t[]){0x4D}, 1, 0},
    {0xB1, (uint8_t[]){0x37}, 1, 0},
    {0xB2, (uint8_t[]){0x87}, 1, 0},
    {0xB3, (uint8_t[]){0x80}, 1, 0},
    {0xB5, (uint8_t[]){0x4A}, 1, 0},
    {0xB7, (uint8_t[]){0x85}, 1, 0},
    {0xB8, (uint8_t[]){0x21}, 1, 0},
    {0xB9, (uint8_t[]){0x00,0x13}, 2, 0},
    {0xC0, (uint8_t[]){0x09}, 1, 0},
    {0xC1, (uint8_t[]){0x78}, 1, 0},
    {0xC2, (uint8_t[]){0x78}, 1, 0},
    {0xD0, (uint8_t[]){0x88}, 1, 0},
    {0xE0, (uint8_t[]){0x80,0x00,0x02}, 3, 100},
    {0xE1, (uint8_t[]){0x0F,0xA0,0x00,0x00,0x10,0xA0,0x00,0x00,0x00,0x60,0x60}, 11, 0},
    {0xE2, (uint8_t[]){0x30,0x30,0x60,0x60,0x45,0xA0,0x00,0x00,0x46,0xA0,0x00,0x00,0x00}, 13, 0},
    {0xE3, (uint8_t[]){0x00,0x00,0x33,0x33}, 4, 0},
    {0xE4, (uint8_t[]){0x44,0x44}, 2, 0},
    {0xE5, (uint8_t[]){0x0F,0x4A,0xA0,0xA0,0x11,0x4A,0xA0,0xA0,0x13,0x4A,0xA0,0xA0,0x15,0x4A,0xA0,0xA0}, 16, 0},
    {0xE6, (uint8_t[]){0x00,0x00,0x33,0x33}, 4, 0},
    {0xE7, (uint8_t[]){0x44,0x44}, 2, 0},
    {0xE8, (uint8_t[]){0x10,0x4A,0xA0,0xA0,0x12,0x4A,0xA0,0xA0,0x14,0x4A,0xA0,0xA0,0x16,0x4A,0xA0,0xA0}, 16, 0},
    {0xEB, (uint8_t[]){0x02,0x00,0x4E,0x4E,0xEE,0x44,0x00}, 7, 0},
    {0xED, (uint8_t[]){0xFF,0xFF,0x04,0x56,0x72,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x27,0x65,0x40,0xFF,0xFF}, 16, 0},
    {0xEF, (uint8_t[]){0x08,0x08,0x08,0x40,0x3F,0x64}, 6, 0},
    {0xFF, (uint8_t[]){0x77,0x01,0x00,0x00,0x13}, 5, 0},
    {0xE8, (uint8_t[]){0x00,0x0E}, 2, 0},
    {0xFF, (uint8_t[]){0x77,0x01,0x00,0x00,0x00}, 5, 0},
    {0x11, (uint8_t[]){0x00}, 0, 120},
    {0xFF, (uint8_t[]){0x77,0x01,0x00,0x00,0x13}, 5, 0},
    {0xE8, (uint8_t[]){0x00,0x0C}, 2, 10},
    {0xE8, (uint8_t[]){0x00,0x00}, 2, 0},
    {0xFF, (uint8_t[]){0x77,0x01,0x00,0x00,0x00}, 5, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},
    {0x36, (uint8_t[]){0x00}, 1, 0},
    {0x35, (uint8_t[]){0x00}, 1, 0},
    {0x29, (uint8_t[]){0x00}, 0, 20},
};

// ============================================================
// LVGL helpers
// ============================================================
static void lvgl_tick_cb(void *arg)
{
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    esp_lcd_panel_handle_t panel = (esp_lcd_panel_handle_t)drv->user_data;
    esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, color_map);
    lv_disp_flush_ready(drv);
}

static bool lvgl_lock(int timeout_ms)
{
    const TickType_t ticks = (timeout_ms == -1) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTake(lvgl_mux, ticks) == pdTRUE;
}

static void lvgl_unlock(void)
{
    xSemaphoreGive(lvgl_mux);
}

static void lvgl_port_task(void *arg)
{
    uint32_t delay_ms = LVGL_TASK_MAX_DELAY_MS;
    for (;;) {
        if (lvgl_lock(-1)) {
            delay_ms = lv_timer_handler();
            lvgl_unlock();
        }
        if (delay_ms > LVGL_TASK_MAX_DELAY_MS) delay_ms = LVGL_TASK_MAX_DELAY_MS;
        if (delay_ms < LVGL_TASK_MIN_DELAY_MS) delay_ms = LVGL_TASK_MIN_DELAY_MS;
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

// ============================================================
// LCD init
// ============================================================
static esp_lcd_panel_handle_t lcd_init(void)
{
    spi_line_config_t line_config = {
        .cs_io_type = IO_TYPE_GPIO,
        .cs_gpio_num = LCD_IO_SPI_CS,
        .scl_io_type = IO_TYPE_GPIO,
        .scl_gpio_num = LCD_IO_SPI_SCK,
        .sda_io_type = IO_TYPE_GPIO,
        .sda_gpio_num = LCD_IO_SPI_SDO,
        .io_expander = NULL,
    };
    esp_lcd_panel_io_3wire_spi_config_t io_config = ST7701_PANEL_IO_3WIRE_SPI_CONFIG(line_config, 0);
    esp_lcd_panel_io_handle_t io_handle = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_3wire_spi(&io_config, &io_handle));

    esp_lcd_rgb_panel_config_t rgb_config = {
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .psram_trans_align = 64,
        .bounce_buffer_size_px = 10 * LCD_H_RES,
        .num_fbs = 2,
        .data_width = 16,
        .bits_per_pixel = 16,
        .de_gpio_num = LCD_IO_RGB_DE,
        .pclk_gpio_num = LCD_IO_RGB_PCLK,
        .vsync_gpio_num = LCD_IO_RGB_VSYNC,
        .hsync_gpio_num = LCD_IO_RGB_HSYNC,
        .disp_gpio_num = -1,
        .flags.fb_in_psram = true,
        .data_gpio_nums = {
            LCD_IO_RGB_B0, LCD_IO_RGB_B1, LCD_IO_RGB_B2, LCD_IO_RGB_B3, LCD_IO_RGB_B4,
            LCD_IO_RGB_G0, LCD_IO_RGB_G1, LCD_IO_RGB_G2, LCD_IO_RGB_G3, LCD_IO_RGB_G4, LCD_IO_RGB_G5,
            LCD_IO_RGB_R0, LCD_IO_RGB_R1, LCD_IO_RGB_R2, LCD_IO_RGB_R3, LCD_IO_RGB_R4,
        },
        .timings = {
            .pclk_hz = 18 * 1000 * 1000,
            .h_res = LCD_H_RES,
            .v_res = LCD_V_RES,
            .hsync_back_porch = 30,
            .hsync_front_porch = 30,
            .hsync_pulse_width = 6,
            .vsync_back_porch = 20,
            .vsync_front_porch = 20,
            .vsync_pulse_width = 40,
        },
    };

    st7701_vendor_config_t vendor_config = {
        .rgb_config = &rgb_config,
        .init_cmds = lcd_init_cmds,
        .init_cmds_size = sizeof(lcd_init_cmds) / sizeof(lcd_init_cmds[0]),
        .flags = {
            .mirror_by_cmd = 1,
            .enable_io_multiplex = 0,
        },
    };

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_IO_RGB_RESET,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor_config,
    };

    esp_lcd_panel_handle_t panel = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7701(io_handle, &panel_config, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    return panel;
}

// ============================================================
// LVGL display init
// ============================================================
static void lvgl_display_init(esp_lcd_panel_handle_t panel)
{
    static lv_disp_draw_buf_t disp_buf;
    static lv_disp_drv_t disp_drv;

    lv_init();

    lv_color_t *buf1 = (lv_color_t *)heap_caps_malloc(LCD_V_RES * LCD_H_RES * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    lv_color_t *buf2 = (lv_color_t *)heap_caps_malloc(LCD_V_RES * LCD_H_RES * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    lv_disp_draw_buf_init(&disp_buf, buf1, buf2, LCD_V_RES * LCD_H_RES);

    lv_disp_drv_init(&disp_drv);
    disp_drv.draw_buf = &disp_buf;
    disp_drv.hor_res = LCD_H_RES;
    disp_drv.ver_res = LCD_V_RES;
    disp_drv.flush_cb = lvgl_flush_cb;
    disp_drv.user_data = panel;
    lv_disp_drv_register(&disp_drv);

    esp_timer_handle_t tick_timer;
    const esp_timer_create_args_t tick_args = {
        .callback = &lvgl_tick_cb,
        .name = "lvgl_tick",
    };
    ESP_ERROR_CHECK(esp_timer_create(&tick_args, &tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick_timer, LVGL_TICK_PERIOD_MS * 1000));

    lvgl_mux = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(lvgl_port_task, "LVGL", LVGL_TASK_STACK_SIZE, NULL, LVGL_TASK_PRIORITY, NULL, 1);
}

// ============================================================
// Terminal UI
// ============================================================
static void terminal_ui_init(void)
{
    // Black background
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_black(), 0);

    // Header: show IP and port
    lv_obj_t *header = lv_label_create(lv_scr_act());
    lv_obj_set_style_text_color(header, lv_color_make(0, 255, 0), 0);
    lv_obj_set_style_text_font(header, &lv_font_montserrat_16, 0);
    lv_label_set_text(header, "Terminal Display");
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 4);

    // Status label (IP info)
    lv_obj_t *status = lv_label_create(lv_scr_act());
    lv_obj_set_style_text_color(status, lv_color_make(128, 128, 128), 0);
    lv_obj_set_style_text_font(status, &lv_font_montserrat_12, 0);
    lv_label_set_text_fmt(status, "Waiting for WiFi...");
    lv_obj_align(status, LV_ALIGN_TOP_MID, 0, 24);
    // Store status label as user_data on screen so we can update it
    lv_obj_set_user_data(lv_scr_act(), status);

    // Terminal text area
    terminal_label = lv_label_create(lv_scr_act());
    lv_obj_set_style_text_color(terminal_label, lv_color_make(0, 255, 0), 0);
    lv_obj_set_style_text_font(terminal_label, &lv_font_montserrat_12, 0);
    lv_obj_set_width(terminal_label, LCD_H_RES - 10);
    lv_label_set_long_mode(terminal_label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(terminal_label, "Waiting for data on TCP port...");
    lv_obj_align(terminal_label, LV_ALIGN_TOP_LEFT, 5, 44);

    snprintf(terminal_buf, sizeof(terminal_buf), "Waiting for data...");
}

static void terminal_update_text(const char *text)
{
    if (lvgl_lock(100)) {
        snprintf(terminal_buf, sizeof(terminal_buf), "%s", text);
        lv_label_set_text(terminal_label, terminal_buf);
        lvgl_unlock();
    }
}

static void terminal_update_status(const char *text)
{
    if (lvgl_lock(100)) {
        lv_obj_t *status = (lv_obj_t *)lv_obj_get_user_data(lv_scr_act());
        if (status) {
            lv_label_set_text(status, text);
        }
        lvgl_unlock();
    }
}

// ============================================================
// WiFi
// ============================================================
static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi disconnected, reconnecting...");
        terminal_update_status("WiFi disconnected, reconnecting...");
        esp_wifi_connect();
    } else if (id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        snprintf(ip_addr_str, sizeof(ip_addr_str), IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "Got IP: %s", ip_addr_str);
        char status_text[64];
        snprintf(status_text, sizeof(status_text), "IP: %s  Port: %d", ip_addr_str, TCP_SERVER_PORT);
        terminal_update_status(status_text);
    }
}

static void wifi_init(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t any_wifi, got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, &any_wifi));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, &got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASSWORD,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

// ============================================================
// TCP server
// ============================================================
static void tcp_server_task(void *arg)
{
    char rx_buf[4096];

    while (1) {
        int listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
        if (listen_sock < 0) {
            ESP_LOGE(TAG, "Failed to create socket");
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        int opt = 1;
        setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        struct sockaddr_in addr = {
            .sin_family = AF_INET,
            .sin_port = htons(TCP_SERVER_PORT),
            .sin_addr.s_addr = htonl(INADDR_ANY),
        };

        if (bind(listen_sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
            ESP_LOGE(TAG, "Bind failed");
            close(listen_sock);
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        if (listen(listen_sock, 1) != 0) {
            ESP_LOGE(TAG, "Listen failed");
            close(listen_sock);
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        ESP_LOGI(TAG, "TCP server listening on port %d", TCP_SERVER_PORT);

        while (1) {
            struct sockaddr_in client_addr;
            socklen_t client_len = sizeof(client_addr);
            int client_sock = accept(listen_sock, (struct sockaddr *)&client_addr, &client_len);
            if (client_sock < 0) {
                ESP_LOGE(TAG, "Accept failed");
                break;
            }

            ESP_LOGI(TAG, "Client connected");

            // Read all data from this connection
            int total = 0;
            int len;
            while ((len = recv(client_sock, rx_buf + total, sizeof(rx_buf) - total - 1, 0)) > 0) {
                total += len;
                if (total >= (int)sizeof(rx_buf) - 1) break;
            }

            if (total > 0) {
                rx_buf[total] = '\0';
                ESP_LOGI(TAG, "Received %d bytes", total);
                terminal_update_text(rx_buf);
            }

            close(client_sock);
        }

        close(listen_sock);
    }
}

// ============================================================
// Main
// ============================================================
void app_main(void)
{
    // Backlight on
    lcd_bl_pwm_bsp_init(LCD_PWM_MODE_255);

    // Init LCD hardware
    esp_lcd_panel_handle_t panel = lcd_init();

    // Init LVGL display
    lvgl_display_init(panel);

    // Create terminal UI
    if (lvgl_lock(-1)) {
        terminal_ui_init();
        lvgl_unlock();
    }

    // Init WiFi
    wifi_init();

    // Start TCP server
    xTaskCreatePinnedToCore(tcp_server_task, "tcp_server", 8 * 1024, NULL, 4, NULL, 0);
}
