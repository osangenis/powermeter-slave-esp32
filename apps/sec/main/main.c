/*
 * SEC (secondary) firmware.
 *
 *   COLL --Wi-Fi--> power_link receiver --\
 *                                          +--> screen (total power, % used by the Wallbox)
 *   Wallbox Pulsar Max --> wallbox -------/
 *
 * main.c only wires the components together; the logic lives in them.
 */
#include "board.h"
#include "net_wifi.h"
#include "power_link.h"
#include "ui_common.h"
#include "wallbox.h"
#include "screen.h"

static power_reading_t s_total;
static wallbox_status_t s_wallbox;

static void on_power_reading(const power_reading_t *reading, void *user_ctx)
{
    s_total = *reading;
    screen_show(&s_total, &s_wallbox);
}

static void on_wallbox_status(const wallbox_status_t *status, void *user_ctx)
{
    s_wallbox = *status;
    screen_show(&s_total, &s_wallbox);
}

void app_main(void)
{
    ESP_ERROR_CHECK(board_display_init());
    ui_common_init();
    screen_init();

    ESP_ERROR_CHECK(net_wifi_start());
    power_link_receiver_start(on_power_reading, NULL);

    wallbox_start(on_wallbox_status, NULL);
}
