#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "app_config.h"
#include "demo_source.h"

#define DEMO_PERIOD_MS     2000
/* readings range from 0 to this share of the contract, so every band shows up */
#define DEMO_MAX_PCT       125

static demo_source_on_reading_t s_on_reading;
static void *s_user_ctx;

static float random_between(float min, float max)
{
    return min + (max - min) * ((float)esp_random() / (float)UINT32_MAX);
}

static void demo_task(void *arg)
{
    power_reading_t reading = {.demo = true};
    while (1) {
        reading.sequence++;
        reading.timestamp_ms = esp_timer_get_time() / 1000;
        reading.power_w = random_between(0, APP_CONTRACT_POWER_W * DEMO_MAX_PCT / 100.0f);
        reading.voltage_v = random_between(225, 238);
        reading.current_a = reading.power_w / reading.voltage_v;
        reading.energy_kwh += reading.power_w / 1000.0f * DEMO_PERIOD_MS / 3600000.0f;
        s_on_reading(&reading, s_user_ctx);
        vTaskDelay(pdMS_TO_TICKS(DEMO_PERIOD_MS));
    }
}

esp_err_t demo_source_start(demo_source_on_reading_t on_reading, void *user_ctx)
{
    s_on_reading = on_reading;
    s_user_ctx = user_ctx;
    return xTaskCreate(demo_task, "demo", 4096, NULL, 3, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
