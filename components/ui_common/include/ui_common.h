/*
 * ui_common: look and feel shared by the COLL and SEC screens: the power
 * gauge, power levels and their colours, number formatting and the
 * Wi-Fi/link status icons. Each app decides what to show in main/screen.c.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "lvgl.h"
#include "power_reading.h"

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
 *   top left  - link to the other board (on COLL: SEC answers; on SEC: COLL is sending)
 */
void ui_common_set_wifi_connected(bool connected);
void ui_common_set_link_alive(bool alive);

/*
 * The line at the bottom of the screen. It always shows the temperature of
 * this board's chip in Celsius, refreshed every few seconds; screens can add
 * their own items to it (the gauge adds the DEMO badge).
 */
lv_obj_t *ui_common_footer(void);

/* Format a power value for display, e.g. "850 W" or "3.42 kW" */
void ui_common_format_power(float watts, char *buf, size_t buf_size);

/*
 * The power gauge (ui_gauge.c). Create it once after ui_common_init; it starts
 * empty. It then shows either a reading (big number, colour by level, flashing
 * when far over the contract, DEMO badge for simulated readings) or, with no
 * number at all, a short status text such as "No Wi-Fi".
 */
void ui_gauge_create(void);
void ui_gauge_show_reading(const power_reading_t *reading);
void ui_gauge_show_status(const char *text);
