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

#define ICON_COLOR_UP       lv_color_hex(0x2ECC40)
#define ICON_COLOR_DOWN     lv_color_hex(0xFF2020)
#define ICON_COLOR_UNKNOWN  lv_color_hex(0x707070)

static lv_obj_t *s_wifi_icon;
static lv_obj_t *s_link_icon;

static lv_obj_t *create_icon(lv_obj_t *screen, const char *symbol, lv_align_t align, int x)
{
    lv_obj_t *icon = lv_label_create(screen);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(icon, ICON_COLOR_UNKNOWN, 0);
    lv_obj_align(icon, align, x, 3);
    return icon;
}

static void set_icon(lv_obj_t *icon, bool up)
{
    if (!icon) {
        return; /* ui_common_init has not run yet */
    }
    board_display_lock();
    lv_obj_set_style_text_color(icon, up ? ICON_COLOR_UP : ICON_COLOR_DOWN, 0);
    board_display_unlock();
}

void ui_common_init(void)
{
    board_display_lock();
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_text_color(screen, lv_color_white(), 0);
    lv_obj_set_scrollable(screen, false);
    /* the corners are outside the round gauges, so the icons never overlap a screen */
    s_link_icon = create_icon(screen, LV_SYMBOL_UPLOAD, LV_ALIGN_TOP_LEFT, 4);
    s_wifi_icon = create_icon(screen, LV_SYMBOL_WIFI, LV_ALIGN_TOP_RIGHT, -4);
    board_display_unlock();
}

void ui_common_set_wifi_connected(bool connected)
{
    set_icon(s_wifi_icon, connected);
}

void ui_common_set_link_alive(bool alive)
{
    set_icon(s_link_icon, alive);
}

void ui_common_format_power(float watts, char *buf, size_t buf_size)
{
    if (watts > -1000.0f && watts < 1000.0f) {
        snprintf(buf, buf_size, "%d W", (int)watts);
    } else {
        snprintf(buf, buf_size, "%.2f kW", watts / 1000.0f);
    }
}
