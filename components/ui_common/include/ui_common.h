/*
 * ui_common: look and feel shared by the COLL and SEC screens (power
 * levels and their colours, number formatting, the Wi-Fi/link status bar).
 * Each app builds its own screen on top of this in main/screen.c.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "lvgl.h"

/*
 * 84 px font for the main reading. Contains only the characters 0-9, "." and "-".
 * Generated from LVGL's Montserrat-Medium.ttf; the command is in the file's header.
 */
LV_FONT_DECLARE(ui_font_digits_84);

/* Where a power value sits relative to the contracted power (see app_config.h) */
typedef enum {
    UI_POWER_OK,     /* comfortably below the contract: green */
    UI_POWER_NEAR,   /* within the "near" band below the contract: orange */
    UI_POWER_OVER,   /* above the contract, inside the tolerated band: red */
    UI_POWER_ALARM,  /* beyond the tolerated band: flashing red */
} ui_power_level_t;

ui_power_level_t ui_common_power_level(float watts);
lv_color_t ui_common_level_color(ui_power_level_t level);
const char *ui_common_level_name(ui_power_level_t level);

/* Apply the shared theme to the active screen. Call after board_display_init. */
void ui_common_init(void);

/*
 * Status icons shown on both devices, grey until first set, then green or red:
 *   top right - Wi-Fi connection
 *   top left  - link to the other end (SEC, or the healthcheck server in the COLL demo)
 */
void ui_common_set_wifi_connected(bool connected);
void ui_common_set_link_alive(bool alive);

/* Format a power value for display, e.g. "850 W" or "3.42 kW" */
void ui_common_format_power(float watts, char *buf, size_t buf_size);
