#include <stdio.h>
#include "ui_common.h"
#include "app_config.h"
#include "board.h"
#include "thermal_guard.h"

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

#define TEMPERATURE_PERIOD_MS 1000

static lv_obj_t *s_wifi_icon;
static lv_obj_t *s_link_icon;
static lv_obj_t *s_footer;
static lv_obj_t *s_temperature;
static lv_obj_t *s_overheat_notice;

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

/* Runs inside the LVGL task, which already holds the display lock. */
static void temperature_cb(lv_timer_t *timer)
{
    float celsius;
    thermal_level_t level;
    if (!thermal_guard_get(&celsius, &level)) {
        return; /* no measurement yet, or the app does not run the guard */
    }
    lv_label_set_text_fmt(s_temperature, "%d\xC2\xB0" "C", (int)(celsius + 0.5f));
    lv_obj_set_style_text_color(s_temperature,
                                level == THERMAL_OK ? lv_color_hex(0xB0B0B0)
                                : level == THERMAL_WARN ? ui_common_level_color(UI_POWER_NEAR)
                                : ui_common_level_color(UI_POWER_OVER), 0);

    /* about to sleep: cover whatever the screen shows with a notice */
    if (level == THERMAL_SHUTDOWN && !s_overheat_notice) {
        s_overheat_notice = lv_obj_create(lv_layer_top());
        lv_obj_remove_style_all(s_overheat_notice);
        lv_obj_set_size(s_overheat_notice, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_color(s_overheat_notice, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(s_overheat_notice, LV_OPA_COVER, 0);
        lv_obj_t *text = lv_label_create(s_overheat_notice);
        lv_obj_set_style_text_font(text, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(text, ui_common_level_color(UI_POWER_OVER), 0);
        lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_text_fmt(text, "Too hot: %d\xC2\xB0" "C\nSleeping %d min\nto cool down",
                              (int)(celsius + 0.5f), (APP_TEMP_SLEEP_S + 59) / 60);
        lv_obj_center(text);
    }
}

lv_obj_t *ui_common_footer(void)
{
    return s_footer;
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

    /* bottom line, below the gauge: items sit side by side, centred as a group */
    s_footer = lv_obj_create(screen);
    lv_obj_remove_style_all(s_footer);
    lv_obj_set_size(s_footer, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s_footer, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(s_footer, 10, 0);
    lv_obj_align(s_footer, LV_ALIGN_BOTTOM_MID, 0, -6);

    s_temperature = lv_label_create(s_footer);
    lv_obj_set_style_text_color(s_temperature, lv_color_hex(0xB0B0B0), 0);
    lv_label_set_text(s_temperature, "");
    lv_timer_t *timer = lv_timer_create(temperature_cb, TEMPERATURE_PERIOD_MS, NULL);
    lv_timer_ready(timer); /* first reading right away */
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
