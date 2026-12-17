/*
 * ui_common: look and feel shared by the COLL and SEC screens (theme,
 * fonts, number formatting, the Wi-Fi/link status bar). Each app builds
 * its own screen on top of this in main/screen.c.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* Apply the shared theme to the active screen. Call after board_display_init. */
void ui_common_init(void);

/* Status bar shown on both devices */
void ui_common_set_wifi_connected(bool connected);
void ui_common_set_link_alive(bool alive);

/* Format a power value for display, e.g. "850 W" or "3.42 kW" */
void ui_common_format_power(float watts, char *buf, size_t buf_size);
