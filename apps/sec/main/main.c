/*
 * SEC (secondary) firmware.
 *
 *   COLL --Wi-Fi--> power_link receiver --> screen (total power)
 *
 * SEC announces itself on the network and COLL posts readings to it. The
 * screen shows a reading only while Wi-Fi is up and COLL is sending.
 * Still to come: the Wallbox consumption (wallbox component) and its share
 * of the total on the screen.
 *
 * main.c only wires the components together; the logic lives in them.
 */
#include "esp_log.h"
#include "board.h"
#include "thermal_guard.h"
#include "net_wifi.h"
#include "power_link.h"
#include "ui_common.h"
#include "screen.h"

static const char *TAG = "sec";

static void on_wifi_change(bool connected, void *user_ctx)
{
    ui_common_set_wifi_connected(connected);
    screen_on_wifi(connected);
}

static void on_power_reading(const power_reading_t *reading, void *user_ctx)
{
    ESP_LOGI(TAG, "reading from COLL: %.0f W%s", (double)reading->power_w, reading->demo ? " (demo)" : "");
    screen_on_reading(reading);
}

void app_main(void)
{
    thermal_guard_start(); /* first: after an overheating sleep it may go back to sleep */
    ESP_ERROR_CHECK(board_display_init());
    ui_common_init();
    screen_init();

    net_wifi_set_listener(on_wifi_change, NULL);
    ESP_ERROR_CHECK(net_wifi_start());
    ESP_ERROR_CHECK(power_link_receiver_start(on_power_reading, NULL));
}
