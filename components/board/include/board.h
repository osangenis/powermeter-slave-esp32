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
