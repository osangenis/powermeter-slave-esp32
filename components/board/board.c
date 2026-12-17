#include <sys/lock.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "lvgl.h"
#include "driver/temperature_sensor.h"
#include "board.h"

#define LCD_HOST            SPI2_HOST
#define LCD_PIXEL_CLOCK_HZ  (20 * 1000 * 1000)
#define BACKLIGHT_PWM_HZ    5000
#define BACKLIGHT_DUTY_BITS LEDC_TIMER_10_BIT
#define BACKLIGHT_DUTY_MAX  ((1 << 10) - 1)
#define LVGL_DRAW_BUF_LINES 20
#define LVGL_TICK_PERIOD_MS 2

static const char *TAG = "board";

static _lock_t s_lvgl_lock;

void board_display_lock(void)
{
    _lock_acquire(&s_lvgl_lock);
}

void board_display_unlock(void)
{
    _lock_release(&s_lvgl_lock);
}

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
        board_display_lock();
        uint32_t wait_ms = lv_timer_handler();
        board_display_unlock();
        if (wait_ms > 500) {
            wait_ms = 500;
        } else if (wait_ms < 10) {
            wait_ms = 10;
        }
        vTaskDelay(pdMS_TO_TICKS(wait_ms));
    }
}

static bool s_backlight_ready;

/* The backlight (active high) is driven by PWM so it can be dimmed. Starts off. */
static esp_err_t backlight_init(void)
{
    gpio_hold_dis(BOARD_LCD_PIN_BACKLIGHT); /* it is held off during a deep sleep */
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = BACKLIGHT_DUTY_BITS,
        .freq_hz = BACKLIGHT_PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "backlight timer");
    const ledc_channel_config_t channel = {
        .gpio_num = BOARD_LCD_PIN_BACKLIGHT,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&channel), TAG, "backlight channel");
    s_backlight_ready = true;
    return ESP_OK;
}

void board_backlight_set(int percent)
{
    if (!s_backlight_ready) {
        return;
    }
    percent = percent < 0 ? 0 : (percent > 100 ? 100 : percent);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, BACKLIGHT_DUTY_MAX * percent / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void board_backlight_off_for_sleep(void)
{
    if (s_backlight_ready) {
        ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
        s_backlight_ready = false;
    }
    gpio_set_direction(BOARD_LCD_PIN_BACKLIGHT, GPIO_MODE_OUTPUT);
    gpio_set_level(BOARD_LCD_PIN_BACKLIGHT, 0);
    gpio_hold_en(BOARD_LCD_PIN_BACKLIGHT);
}

esp_err_t board_display_init(void)
{
    ESP_RETURN_ON_ERROR(backlight_init(), TAG, "backlight");

    spi_bus_config_t buscfg = {
        .sclk_io_num = BOARD_LCD_PIN_SCLK,
        .mosi_io_num = BOARD_LCD_PIN_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = BOARD_LCD_H_RES * LVGL_DRAW_BUF_LINES * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO), TAG, "spi bus");

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = BOARD_LCD_PIN_DC,
        .cs_gpio_num = BOARD_LCD_PIN_CS,
        .pclk_hz = LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi(LCD_HOST, &io_config, &io), TAG, "panel io");

    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BOARD_LCD_PIN_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB, /* verified on the device: BGR swaps red and blue */
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(io, &panel_config, &panel), TAG, "panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel), TAG, "panel reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel), TAG, "panel init");
    /* this panel needs colour inversion and no mirroring (verified on the device) */
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(panel, true), TAG, "panel invert");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(panel, false, false), TAG, "panel mirror");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel, true), TAG, "panel on");

    lv_init();
    lv_display_t *display = lv_display_create(BOARD_LCD_H_RES, BOARD_LCD_V_RES);
    size_t buf_sz = BOARD_LCD_H_RES * LVGL_DRAW_BUF_LINES * sizeof(lv_color16_t);
    void *buf1 = spi_bus_dma_memory_alloc(LCD_HOST, buf_sz, 0);
    void *buf2 = spi_bus_dma_memory_alloc(LCD_HOST, buf_sz, 0);
    ESP_RETURN_ON_FALSE(buf1 && buf2, ESP_ERR_NO_MEM, TAG, "draw buffers");
    lv_display_set_buffers(display, buf1, buf2, buf_sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_user_data(display, panel);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(display, lvgl_flush_cb);
    lv_obj_set_style_bg_color(lv_display_get_screen_active(display), lv_color_black(), 0);

    const esp_timer_create_args_t tick_args = {
        .callback = lvgl_tick_cb,
        .name = "lvgl_tick",
    };
    esp_timer_handle_t tick_timer = NULL;
    ESP_RETURN_ON_ERROR(esp_timer_create(&tick_args, &tick_timer), TAG, "tick timer");
    ESP_RETURN_ON_ERROR(esp_timer_start_periodic(tick_timer, LVGL_TICK_PERIOD_MS * 1000), TAG, "tick start");

    const esp_lcd_panel_io_callbacks_t cbs = {
        .on_color_trans_done = on_flush_done,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_register_event_callbacks(io, &cbs, display), TAG, "io callbacks");

    xTaskCreate(lvgl_task, "lvgl", 8 * 1024, NULL, 2, NULL);

    /* let the first (black) frame reach the panel before lighting it */
    vTaskDelay(pdMS_TO_TICKS(150));
    board_backlight_set(100);
    return ESP_OK;
}

esp_err_t board_temperature_read(float *celsius)
{
    static temperature_sensor_handle_t sensor; /* started on first use */
    if (!sensor) {
        /* the chip sits around 60 C with Wi-Fi and the backlight on: use the range with headroom above that */
        temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(20, 100);
        ESP_RETURN_ON_ERROR(temperature_sensor_install(&config, &sensor), TAG, "temperature sensor install");
        esp_err_t err = temperature_sensor_enable(sensor);
        if (err != ESP_OK) {
            temperature_sensor_uninstall(sensor);
            sensor = NULL;
            return err;
        }
        ESP_RETURN_ON_ERROR(temperature_sensor_get_celsius(sensor, celsius), TAG, "temperature read");
        ESP_LOGI(TAG, "chip temperature sensor started: %.1f C", (double)*celsius);
        return ESP_OK;
    }
    return temperature_sensor_get_celsius(sensor, celsius);
}
