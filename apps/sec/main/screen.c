#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "app_config.h"
#include "ui_common.h"
#include "screen.h"

#define CHECK_PERIOD_MS 500

typedef enum {
    SHOWING_NOTHING,
    SHOWING_NO_WIFI,
    SHOWING_WAITING,
    SHOWING_READING,
} shown_t;

static const char *TAG = "screen";

static TaskHandle_t s_task;
static SemaphoreHandle_t s_mutex;
static bool s_wifi_up;
static bool s_have_reading;
static power_reading_t s_reading;
static int64_t s_reading_at_ms;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

/* The only place that draws: decides what the screen shows from the current state. */
static void screen_task(void *arg)
{
    shown_t shown = SHOWING_NOTHING;
    int64_t shown_reading_at_ms = -1;

    while (1) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        bool wifi_up = s_wifi_up;
        bool fresh = s_have_reading && now_ms() - s_reading_at_ms <= APP_LINK_STALE_MS;
        power_reading_t reading = s_reading;
        int64_t reading_at_ms = s_reading_at_ms;
        xSemaphoreGive(s_mutex);

        shown_t wanted = !wifi_up ? SHOWING_NO_WIFI : (fresh ? SHOWING_READING : SHOWING_WAITING);
        if (wanted != shown) {
            ESP_LOGI(TAG, "%s", wanted == SHOWING_NO_WIFI ? "no Wi-Fi: hiding readings"
                     : wanted == SHOWING_WAITING ? "no fresh reading from COLL: hiding readings"
                     : "showing readings from COLL");
            ui_common_set_link_alive(wanted == SHOWING_READING);
            if (wanted == SHOWING_NO_WIFI) {
                ui_gauge_show_status("No Wi-Fi");
            } else if (wanted == SHOWING_WAITING) {
                ui_gauge_show_status("Waiting\nfor COLL");
            }
        }
        if (wanted == SHOWING_READING && (shown != SHOWING_READING || reading_at_ms != shown_reading_at_ms)) {
            ui_gauge_show_reading(&reading);
            shown_reading_at_ms = reading_at_ms;
        }
        shown = wanted;

        /* woken early by a new reading or a Wi-Fi change; otherwise re-check for staleness */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(CHECK_PERIOD_MS));
    }
}

void screen_init(void)
{
    ui_gauge_create();
    s_mutex = xSemaphoreCreateMutex();
    xTaskCreate(screen_task, "screen", 4096, NULL, 3, &s_task);
}

void screen_on_wifi(bool connected)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_wifi_up = connected;
    xSemaphoreGive(s_mutex);
    xTaskNotifyGive(s_task);
}

void screen_on_reading(const power_reading_t *reading)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_reading = *reading;
    s_reading_at_ms = now_ms();
    s_have_reading = true;
    xSemaphoreGive(s_mutex);
    xTaskNotifyGive(s_task);
}
