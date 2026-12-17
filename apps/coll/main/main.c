/*
 * COLL (collector) firmware.
 *
 *   EM112 power meter --> em112 --> screen (current readings)
 *                              \--> power_link sender --Wi-Fi--> SEC
 *
 * main.c only wires the components together; the logic lives in them.
 * In a demo build (CONFIG_COLL_DEMO_MODE) random readings replace the
 * meter and nothing is sent to SEC.
 */
#include "sdkconfig.h"
#include "esp_log.h"
#include "board.h"
#include "wifi_station.h"
#include "power_link.h"
#include "ui_common.h"
#include "em112.h"
#include "demo_source.h"
#include "screen.h"

#if CONFIG_COLL_DEMO_MODE

static const char *TAG = "coll";

static void on_demo_reading(const power_reading_t *reading, void *user_ctx)
{
    ESP_LOGI(TAG, "demo reading: %.0f W -> %s", reading->power_w,
             ui_common_level_name(ui_common_power_level(reading->power_w)));
    screen_show_reading(reading);
}

#else

static void on_meter_reading(const power_reading_t *reading, void *user_ctx)
{
    screen_show_reading(reading);
    power_link_send(reading);
}

#endif

void app_main(void)
{
    ESP_ERROR_CHECK(board_display_init());
    ui_common_init();

#if CONFIG_COLL_DEMO_MODE
    ESP_LOGW(TAG, "DEMO MODE: readings are random");
    screen_init(true);
    demo_source_start(on_demo_reading, NULL);
#else
    screen_init(false);
    wifi_station_start();
    power_link_sender_start();
    em112_start(on_meter_reading, NULL);
#endif
}
