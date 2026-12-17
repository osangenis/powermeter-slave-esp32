#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "app_config.h"
#include "board.h"
#include "net_wifi.h"
#include "thermal_guard.h"

#define CHECK_PERIOD_MS      5000
/* time for the screen to show the overheating notice before the board sleeps */
#define SHUTDOWN_NOTICE_MS   4000

static const char *TAG = "thermal";

static volatile bool s_valid;
static volatile float s_celsius;
static volatile thermal_level_t s_level = THERMAL_OK;

static const char *level_name(thermal_level_t level)
{
    switch (level) {
    case THERMAL_OK:
        return "ok";
    case THERMAL_WARN:
        return "warm";
    case THERMAL_REDUCE:
        return "hot: reducing heat";
    default:
        return "too hot: shutting down";
    }
}

/* A level is entered at its threshold and left only HYSTERESIS below it. */
static thermal_level_t next_level(thermal_level_t current, float celsius)
{
    static const float thresholds[] = {
        [THERMAL_WARN] = APP_TEMP_WARN_C,
        [THERMAL_REDUCE] = APP_TEMP_REDUCE_C,
        [THERMAL_SHUTDOWN] = APP_TEMP_SHUTDOWN_C,
    };
    thermal_level_t level = THERMAL_OK;
    for (thermal_level_t l = THERMAL_WARN; l <= THERMAL_SHUTDOWN; l++) {
        float threshold = thresholds[l] - (l <= current ? APP_TEMP_HYSTERESIS_C : 0);
        if (celsius >= threshold) {
            level = l;
        }
    }
    return level;
}

static void sleep_until_cooler(void)
{
    board_backlight_off_for_sleep();
    esp_sleep_enable_timer_wakeup((uint64_t)APP_TEMP_SLEEP_S * 1000000ULL);
    esp_deep_sleep_start(); /* does not return: the board restarts when it wakes */
}

static void thermal_task(void *arg)
{
    while (1) {
        float celsius;
        if (board_temperature_read(&celsius) == ESP_OK) {
            thermal_level_t level = next_level(s_level, celsius);
            s_celsius = celsius;
            s_valid = true;
            if (level != s_level) {
                ESP_LOGW(TAG, "%.1f C: %s", (double)celsius, level_name(level));
                bool reduce = level >= THERMAL_REDUCE;
                if (reduce != (s_level >= THERMAL_REDUCE)) {
                    board_backlight_set(reduce ? APP_TEMP_DIM_BACKLIGHT_PCT : 100);
                    net_wifi_set_power_save(reduce);
                }
                s_level = level;
            }
            if (level == THERMAL_SHUTDOWN) {
                ESP_LOGE(TAG, "sleeping for %d s to cool down", APP_TEMP_SLEEP_S);
                vTaskDelay(pdMS_TO_TICKS(SHUTDOWN_NOTICE_MS));
                sleep_until_cooler();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(CHECK_PERIOD_MS));
    }
}

void thermal_guard_start(void)
{
    /* The timer only wakes the board after an overheating sleep. Asleep, the chip
     * produces no heat, so what it reads now is how hot its surroundings are. */
    if (esp_sleep_get_wakeup_causes() & (1U << ESP_SLEEP_WAKEUP_TIMER)) {
        float celsius;
        if (board_temperature_read(&celsius) == ESP_OK && celsius >= APP_TEMP_WARN_C) {
            ESP_LOGE(TAG, "still %.1f C after sleeping: sleeping %d s more", (double)celsius, APP_TEMP_SLEEP_S);
            sleep_until_cooler();
        }
        ESP_LOGW(TAG, "cooled down after an overheating sleep: resuming");
    }
    xTaskCreate(thermal_task, "thermal", 3072, NULL, 5, NULL);
}

bool thermal_guard_get(float *celsius, thermal_level_t *level)
{
    if (!s_valid) {
        return false;
    }
    *celsius = s_celsius;
    *level = s_level;
    return true;
}
