/*
 * Hello world for the Waveshare ESP32-C6-LCD-1.3.
 * Prints to the serial console and shows the same greeting on the LCD.
 */
#include <stdio.h>
#include <sys/lock.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_chip_info.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "lvgl.h"

static const char *TAG = "hello";

/* LCD wiring of the Waveshare ESP32-C6-LCD-1.3 (ST7789, 240x240, SPI) */
#define LCD_HOST            SPI2_HOST
#define LCD_PIXEL_CLOCK_HZ  (20 * 1000 * 1000)
#define LCD_PIN_SCLK        7
#define LCD_PIN_MOSI        6
#define LCD_PIN_CS          14
#define LCD_PIN_DC          15
#define LCD_PIN_RST         21
#define LCD_PIN_BACKLIGHT   22
#define LCD_BACKLIGHT_ON    1
#define LCD_H_RES           240
#define LCD_V_RES           240

#define LVGL_DRAW_BUF_LINES 20
#define LVGL_TICK_PERIOD_MS 2

/* LVGL is not thread-safe: take this lock around every LVGL call */
static _lock_t lvgl_lock;

static bool on_flush_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
    lv_display_flush_ready((lv_display_t *)user_ctx);
    return false;
}

static void lvgl_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    esp_lcd_panel_handle_t panel = lv_display_get_user_data(disp);
    /* the SPI LCD is big-endian, so swap the RGB565 bytes */
    lv_draw_sw_rgb565_swap(px_map, lv_area_get_size(area));
    esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, px_map);
}

static void lvgl_tick_cb(void *arg)
{
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

static void lvgl_task(void *arg)
{
    while (1) {
        _lock_acquire(&lvgl_lock);
        uint32_t wait_ms = lv_timer_handler();
        _lock_release(&lvgl_lock);
        if (wait_ms > 500) {
            wait_ms = 500;
        } else if (wait_ms < 10) {
            wait_ms = 10;
        }
        vTaskDelay(pdMS_TO_TICKS(wait_ms));
    }
}

static lv_display_t *lcd_init(void)
{
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << LCD_PIN_BACKLIGHT,
    };
    ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));
    gpio_set_level(LCD_PIN_BACKLIGHT, !LCD_BACKLIGHT_ON);

    spi_bus_config_t buscfg = {
        .sclk_io_num = LCD_PIN_SCLK,
        .mosi_io_num = LCD_PIN_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_H_RES * LVGL_DRAW_BUF_LINES * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = LCD_PIN_DC,
        .cs_gpio_num = LCD_PIN_CS,
        .pclk_hz = LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(LCD_HOST, &io_config, &io));

    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_PIN_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_config, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    /* this panel needs colour inversion; no mirroring with the stock ST7789 driver */
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, false, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    lv_init();
    lv_display_t *display = lv_display_create(LCD_H_RES, LCD_V_RES);
    size_t buf_sz = LCD_H_RES * LVGL_DRAW_BUF_LINES * sizeof(lv_color16_t);
    void *buf1 = spi_bus_dma_memory_alloc(LCD_HOST, buf_sz, 0);
    void *buf2 = spi_bus_dma_memory_alloc(LCD_HOST, buf_sz, 0);
    assert(buf1 && buf2);
    lv_display_set_buffers(display, buf1, buf2, buf_sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_user_data(display, panel);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(display, lvgl_flush_cb);

    const esp_timer_create_args_t tick_args = {
        .callback = lvgl_tick_cb,
        .name = "lvgl_tick",
    };
    esp_timer_handle_t tick_timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&tick_args, &tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick_timer, LVGL_TICK_PERIOD_MS * 1000));

    const esp_lcd_panel_io_callbacks_t cbs = {
        .on_color_trans_done = on_flush_done,
    };
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(io, &cbs, display));

    xTaskCreate(lvgl_task, "lvgl", 6 * 1024, NULL, 2, NULL);
    return display;
}

void app_main(void)
{
    printf("Hello world!\n");

    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    printf("This is %s chip with %d CPU core(s), silicon revision v%d.%d\n",
           CONFIG_IDF_TARGET, chip_info.cores, chip_info.revision / 100, chip_info.revision % 100);

    lv_display_t *display = lcd_init();

    _lock_acquire(&lvgl_lock);
    lv_obj_t *screen = lv_display_get_screen_active(display);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Hello world!");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -16);

    lv_obj_t *uptime = lv_label_create(screen);
    lv_label_set_text(uptime, CONFIG_IDF_TARGET);
    lv_obj_set_style_text_color(uptime, lv_palette_main(LV_PALETTE_LIGHT_GREEN), 0);
    lv_obj_align(uptime, LV_ALIGN_CENTER, 0, 24);
    _lock_release(&lvgl_lock);

    /* light the backlight once the first frame has had time to render */
    vTaskDelay(pdMS_TO_TICKS(200));
    gpio_set_level(LCD_PIN_BACKLIGHT, LCD_BACKLIGHT_ON);
    ESP_LOGI(TAG, "LCD ready");

    for (int seconds = 0; ; seconds++) {
        _lock_acquire(&lvgl_lock);
        lv_label_set_text_fmt(uptime, CONFIG_IDF_TARGET "  up %d s", seconds);
        _lock_release(&lvgl_lock);
        printf("Hello world! up %d s\n", seconds);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
