#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_lcd_st7701.h"
#include "esp_lcd_panel_io_additions.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"
#include "driver/gpio.h"
#include "lvgl.h"
#include "user_config.h"
#include "lcd_bl_pwm_bsp.h"

static const char *TAG = "imgview";

static SemaphoreHandle_t lvgl_mux = NULL;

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
static void lvgl_tick_cb(void *arg) { lv_tick_inc(LVGL_TICK_PERIOD_MS); }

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

static void lvgl_unlock(void) { xSemaphoreGive(lvgl_mux); }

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
// LVGL filesystem driver (POSIX)
// ============================================================
static void *fs_open(lv_fs_drv_t *drv, const char *path, lv_fs_mode_t mode)
{
    (void)drv;
    const char *flags = (mode == LV_FS_MODE_WR) ? "wb" : "rb";
    return fopen(path, flags);
}

static lv_fs_res_t fs_close(lv_fs_drv_t *drv, void *fp)
{
    (void)drv;
    fclose((FILE *)fp);
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_read(lv_fs_drv_t *drv, void *fp, void *buf, uint32_t btr, uint32_t *br)
{
    (void)drv;
    *br = fread(buf, 1, btr, (FILE *)fp);
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_seek(lv_fs_drv_t *drv, void *fp, uint32_t pos, lv_fs_whence_t whence)
{
    (void)drv;
    int w = SEEK_SET;
    if (whence == LV_FS_SEEK_CUR) w = SEEK_CUR;
    else if (whence == LV_FS_SEEK_END) w = SEEK_END;
    fseek((FILE *)fp, pos, w);
    return LV_FS_RES_OK;
}

static lv_fs_res_t fs_tell(lv_fs_drv_t *drv, void *fp, uint32_t *pos)
{
    (void)drv;
    *pos = ftell((FILE *)fp);
    return LV_FS_RES_OK;
}

static void lvgl_fs_init(void)
{
    static lv_fs_drv_t drv;
    lv_fs_drv_init(&drv);
    drv.letter = 'S';
    drv.open_cb = fs_open;
    drv.close_cb = fs_close;
    drv.read_cb = fs_read;
    drv.seek_cb = fs_seek;
    drv.tell_cb = fs_tell;
    lv_fs_drv_register(&drv);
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

    // Register POSIX filesystem driver for LVGL
    lvgl_fs_init();
}

// ============================================================
// SD card init (pins shared with LCD SPI, init AFTER LCD)
// ============================================================
static bool sdcard_init(void)
{
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024,
    };

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.max_freq_khz = SDMMC_FREQ_HIGHSPEED;

    sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
    slot_config.width = 1;
    slot_config.clk = SDMMC_CLK_PIN;
    slot_config.cmd = SDMMC_CMD_PIN;
    slot_config.d0 = SDMMC_D0_PIN;

    sdmmc_card_t *card = NULL;
    esp_err_t ret = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &card);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SD card mount failed: %s", esp_err_to_name(ret));
        return false;
    }

    sdmmc_card_print_info(stdout, card);
    return true;
}

// ============================================================
// Main
// ============================================================
void app_main(void)
{
    lcd_bl_pwm_bsp_init(LCD_PWM_MODE_255);

    // Init LCD (must be before SD card — shared pins)
    esp_lcd_panel_handle_t panel = lcd_init();
    lvgl_display_init(panel);

    // Init SD card
    if (!sdcard_init()) {
        if (lvgl_lock(-1)) {
            lv_obj_set_style_bg_color(lv_scr_act(), lv_color_black(), 0);
            lv_obj_t *label = lv_label_create(lv_scr_act());
            lv_obj_set_style_text_color(label, lv_color_make(255, 0, 0), 0);
            lv_label_set_text(label, "SD card mount failed!");
            lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
            lvgl_unlock();
        }
        return;
    }

    ESP_LOGI(TAG, "SD card mounted");

    // Display SJPG from SD card via LVGL filesystem driver
    if (lvgl_lock(-1)) {
        lv_obj_set_style_bg_color(lv_scr_act(), lv_color_black(), 0);

        lv_obj_t *img = lv_img_create(lv_scr_act());
        lv_img_set_src(img, "S:/sdcard/gladiia.sjpg");
        lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);

        lvgl_unlock();
    }

    ESP_LOGI(TAG, "Image displayed");
}
