#include <stdio.h>
#include "ui_common.h"
#include "app_config.h"
#include "board.h"

ui_power_level_t ui_common_power_level(float watts)
{
    const float contract = APP_CONTRACT_POWER_W;
    if (watts > contract * (100 + APP_OVER_BAND_PCT) / 100.0f) {
        return UI_POWER_ALARM;
    }
    if (watts > contract) {
        return UI_POWER_OVER;
    }
    if (watts >= contract * (100 - APP_NEAR_BAND_PCT) / 100.0f) {
        return UI_POWER_NEAR;
    }
    return UI_POWER_OK;
}

lv_color_t ui_common_level_color(ui_power_level_t level)
{
    switch (level) {
    case UI_POWER_OK:
        return lv_color_hex(0x2ECC40);
    case UI_POWER_NEAR:
        return lv_color_hex(0xFF8C00);
    default:
        return lv_color_hex(0xFF2020);
    }
}

const char *ui_common_level_name(ui_power_level_t level)
{
    switch (level) {
    case UI_POWER_OK:
        return "green";
    case UI_POWER_NEAR:
        return "orange";
    case UI_POWER_OVER:
        return "red";
    default:
        return "red flashing";
    }
}

void ui_common_init(void)
{
    board_display_lock();
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_text_color(screen, lv_color_white(), 0);
    lv_obj_set_scrollable(screen, false);
    board_display_unlock();
}

void ui_common_set_wifi_connected(bool connected)
{
    /* TODO */
}

void ui_common_set_link_alive(bool alive)
{
    /* TODO */
}

void ui_common_format_power(float watts, char *buf, size_t buf_size)
{
    if (watts > -1000.0f && watts < 1000.0f) {
        snprintf(buf, buf_size, "%d W", (int)watts);
    } else {
        snprintf(buf, buf_size, "%.2f kW", watts / 1000.0f);
    }
}
