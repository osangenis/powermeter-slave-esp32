/*
 * COLL (collector) firmware.
 *
 *   EM112 power meter --> em112 --> screen (current readings)
 *                              \--> power_link sender --Wi-Fi--> SEC
 *
 * main.c only wires the components together; the logic lives in them.
 */
#include "board.h"
#include "wifi_station.h"
#include "power_link.h"
#include "ui_common.h"
#include "em112.h"
#include "screen.h"

static void on_meter_reading(const power_reading_t *reading, void *user_ctx)
{
    screen_show_reading(reading);
    power_link_send(reading);
}

void app_main(void)
{
    board_display_init();
    ui_common_init();
    screen_init();

    wifi_station_start();
    power_link_sender_start();

    em112_start(on_meter_reading, NULL);
}
