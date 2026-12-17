/*
 * board: Waveshare ESP32-C6-LCD-1.3 support, shared by COLL and SEC.
 *
 * Owns the pin map and brings up the LCD (ST7789, 240x240, SPI) with LVGL.
 * Components that require "board" can include lvgl.h.
 */
#pragma once

#include "esp_err.h"

/* LCD wiring */
#define BOARD_LCD_PIN_SCLK       7
#define BOARD_LCD_PIN_MOSI       6
#define BOARD_LCD_PIN_CS         14
#define BOARD_LCD_PIN_DC         15
#define BOARD_LCD_PIN_RST        21
#define BOARD_LCD_PIN_BACKLIGHT  22
#define BOARD_LCD_H_RES          240
#define BOARD_LCD_V_RES          240

/* Start the LCD (black screen, backlight on) and the LVGL task. Call once from app_main. */
esp_err_t board_display_init(void);

/* Take/release the LVGL lock around any lv_* call made outside the LVGL task. */
void board_display_lock(void);
void board_display_unlock(void);

/* Backlight brightness, 0 (off) to 100 (full, the value after board_display_init). */
void board_backlight_set(int percent);

/*
 * Turn the backlight off and keep it off through deep sleep. Call right before
 * esp_deep_sleep_start; the next start-up lights it again.
 */
void board_backlight_off_for_sleep(void);

/*
 * Temperature of the ESP32 chip itself, in degrees Celsius, from its built-in
 * sensor. It runs warmer than the room, more so with Wi-Fi and the backlight on.
 */
esp_err_t board_temperature_read(float *celsius);
