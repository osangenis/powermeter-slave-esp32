/*
 * The power gauge both roles show: the reading as a big number inside an arc,
 * coloured by how close it is to the contracted power.
 */
#include <stdio.h>
#include "app_config.h"
#include "board.h"
#include "ui_common.h"

/* the gauge is full at this share of the contracted power */
#define GAUGE_MAX_PCT    125
#define FLASH_PERIOD_MS  350

static lv_obj_t *s_arc;
static lv_obj_t *s_value;
static lv_obj_t *s_unit;
static lv_obj_t *s_percent;
static lv_obj_t *s_detail;
static lv_obj_t *s_badge;
static lv_obj_t *s_status;
static lv_timer_t *s_flash_timer;
static bool s_flash_on;

static void set_background(bool red)
{
    lv_obj_set_style_bg_color(lv_screen_active(), red ? lv_color_hex(0xD00000) : lv_color_black(), 0);
}

static void flash_cb(lv_timer_t *timer)
{
    s_flash_on = !s_flash_on;
    set_background(s_flash_on);
}

static void stop_flashing(void)
{
    lv_timer_pause(s_flash_timer);
    s_flash_on = false;
    set_background(false);
}

/* reading_visible: the number and its details; otherwise only the status text */
static void set_mode(bool reading_visible)
{
    lv_obj_set_hidden(s_value, !reading_visible);
    lv_obj_set_hidden(s_unit, !reading_visible);
    lv_obj_set_hidden(s_percent, !reading_visible);
    lv_obj_set_hidden(s_detail, !reading_visible);
    lv_obj_set_hidden(s_status, reading_visible);
}

void ui_gauge_create(void)
{
    board_display_lock();
    lv_obj_t *screen = lv_screen_active();

    s_arc = lv_arc_create(screen);
    lv_obj_set_size(s_arc, 236, 236);
    lv_obj_center(s_arc);
    lv_arc_set_bg_angles(s_arc, 135, 45);
    lv_arc_set_range(s_arc, 0, GAUGE_MAX_PCT);
    lv_arc_set_value(s_arc, 0);
    lv_obj_remove_style(s_arc, NULL, LV_PART_KNOB);
    lv_obj_set_clickable(s_arc, false);
    lv_obj_set_style_arc_width(s_arc, 14, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc, 14, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(0x303030), LV_PART_MAIN);

    s_value = lv_label_create(screen);
    lv_obj_set_style_text_font(s_value, &ui_font_digits_84, 0);
    lv_label_set_text(s_value, "");
    lv_obj_align(s_value, LV_ALIGN_CENTER, 0, -8);

    s_unit = lv_label_create(screen);
    lv_obj_set_style_text_font(s_unit, &lv_font_montserrat_20, 0);
    lv_label_set_text(s_unit, "kW");
    lv_obj_align(s_unit, LV_ALIGN_CENTER, 0, 42);

    s_percent = lv_label_create(screen);
    lv_label_set_text(s_percent, "");
    lv_obj_align(s_percent, LV_ALIGN_CENTER, 0, 63);

    s_detail = lv_label_create(screen);
    lv_label_set_text(s_detail, "");
    lv_obj_set_style_text_color(s_detail, lv_color_hex(0xB0B0B0), 0);
    lv_obj_align(s_detail, LV_ALIGN_CENTER, 0, 82);

    s_status = lv_label_create(screen);
    lv_obj_set_style_text_font(s_status, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s_status, lv_color_hex(0xB0B0B0), 0);
    lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(s_status, "");
    lv_obj_center(s_status);

    /* in the footer, to the left of the temperature */
    s_badge = lv_label_create(ui_common_footer());
    lv_label_set_text(s_badge, "DEMO");
    lv_obj_set_style_text_color(s_badge, lv_color_hex(0xFFD000), 0);
    lv_obj_move_to_index(s_badge, 0);
    lv_obj_set_hidden(s_badge, true);

    s_flash_timer = lv_timer_create(flash_cb, FLASH_PERIOD_MS, NULL);
    lv_timer_pause(s_flash_timer);

    set_mode(false);
    board_display_unlock();
}

void ui_gauge_show_reading(const power_reading_t *reading)
{
    ui_power_level_t level = ui_common_power_level(reading->power_w);
    int percent = (int)(reading->power_w * 100.0f / APP_CONTRACT_POWER_W + 0.5f);

    char value[16];
    char contract[16];
    char percent_text[40];
    char detail[32];
    snprintf(value, sizeof(value), "%.2f", (double)(reading->power_w / 1000.0f));
    ui_common_format_power(APP_CONTRACT_POWER_W, contract, sizeof(contract));
    snprintf(percent_text, sizeof(percent_text), "%d%% of %s", percent, contract);
    snprintf(detail, sizeof(detail), "%.0f V   %.1f A", (double)reading->voltage_v, (double)reading->current_a);

    board_display_lock();
    /* on the flashing red background the reading is white; otherwise it carries the level colour */
    lv_color_t color = level == UI_POWER_ALARM ? lv_color_white() : ui_common_level_color(level);
    lv_label_set_text(s_value, value);
    lv_label_set_text(s_percent, percent_text);
    lv_label_set_text(s_detail, detail);
    lv_obj_set_style_text_color(s_value, color, 0);
    lv_obj_set_style_text_color(s_unit, color, 0);
    lv_obj_set_style_arc_color(s_arc, color, LV_PART_INDICATOR);
    lv_arc_set_value(s_arc, percent > GAUGE_MAX_PCT ? GAUGE_MAX_PCT : (percent < 0 ? 0 : percent));
    lv_obj_set_hidden(s_badge, !reading->demo);
    set_mode(true);

    if (level == UI_POWER_ALARM) {
        lv_timer_resume(s_flash_timer);
    } else {
        stop_flashing();
    }
    board_display_unlock();
}

void ui_gauge_show_status(const char *text)
{
    board_display_lock();
    stop_flashing();
    lv_arc_set_value(s_arc, 0);
    lv_obj_set_hidden(s_badge, true);
    lv_label_set_text(s_status, text);
    set_mode(false);
    board_display_unlock();
}
