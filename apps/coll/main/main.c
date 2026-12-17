/*
 * COLL (collector) firmware.
 *
 *   EM112 power meter --> em112 --> screen (current readings)
 *                              \--> power_link sender --Wi-Fi--> SEC
 *
 * main.c only wires the components together; the logic lives in them.
 * In a demo build (CONFIG_COLL_DEMO_MODE) random readings, marked as demo,
 * replace the meter; everything else is the same.
 */
#include "sdkconfig.h"
#include "esp_log.h"
#include "board.h"
#include "thermal_guard.h"
#include "net_wifi.h"
#include "power_link.h"
#include "ui_common.h"
#include "em112.h"
#include "demo_source.h"
#include "screen.h"

static const char *TAG = "coll";

static void on_wifi_change(bool connected, void *user_ctx)
{
    ui_common_set_wifi_connected(connected);
}

static void on_link_status(bool sec_alive, void *user_ctx)
{
    ui_common_set_link_alive(sec_alive);
}

/* every reading, from the meter or the demo source, goes to the screen and to SEC */
static void on_reading(const power_reading_t *reading, void *user_ctx)
{
    ESP_LOGI(TAG, "reading: %.0f W -> %s%s", (double)reading->power_w,
             ui_common_level_name(ui_common_power_level(reading->power_w)), reading->demo ? " (demo)" : "");
    screen_show_reading(reading);
    power_link_send(reading);
}

void app_main(void)
{
    thermal_guard_start(); /* first: after an overheating sleep it may go back to sleep */
    ESP_ERROR_CHECK(board_display_init());
    ui_common_init();
    screen_init();

    net_wifi_set_listener(on_wifi_change, NULL);
    ESP_ERROR_CHECK(net_wifi_start());
    ESP_ERROR_CHECK(power_link_sender_start(on_link_status, NULL));

#if CONFIG_COLL_DEMO_MODE
    ESP_LOGW(TAG, "DEMO MODE: readings are random");
    demo_source_start(on_reading, NULL);
#else
    em112_start(on_reading, NULL);
#endif
}
