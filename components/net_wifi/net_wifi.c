#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "app_config.h"
#include "net_wifi.h"

#define CONNECTED_BIT          BIT0
#define DISCONNECTED_BIT       BIT1

#define ATTEMPTS_PER_NETWORK   2      /* when working through the list */
#define ATTEMPT_TIMEOUT_MS     12000
#define RECONNECT_ATTEMPTS     3      /* to the network that just dropped */
#define RETRY_LIST_DELAY_MS    10000

static const char *TAG = "wifi";

static EventGroupHandle_t s_events;
static net_wifi_listener_t s_listener;
static void *s_listener_ctx;

static void notify(bool connected)
{
    if (s_listener) {
        s_listener(connected, s_listener_ctx);
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *event = data;
        bool was_connected = xEventGroupGetBits(s_events) & CONNECTED_BIT;
        ESP_LOGW(TAG, "disconnected (reason %d)", event->reason);
        xEventGroupClearBits(s_events, CONNECTED_BIT);
        xEventGroupSetBits(s_events, DISCONNECTED_BIT);
        if (was_connected) {
            notify(false);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "connected, IP " IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupClearBits(s_events, DISCONNECTED_BIT);
        xEventGroupSetBits(s_events, CONNECTED_BIT);
        notify(true);
    }
}

/* One connection attempt with the currently set network. */
static bool connect_once(void)
{
    xEventGroupClearBits(s_events, CONNECTED_BIT | DISCONNECTED_BIT);
    if (esp_wifi_connect() != ESP_OK) {
        return false;
    }
    EventBits_t bits = xEventGroupWaitBits(s_events, CONNECTED_BIT | DISCONNECTED_BIT, pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(ATTEMPT_TIMEOUT_MS));
    if (bits & CONNECTED_BIT) {
        return true;
    }
    if (!(bits & DISCONNECTED_BIT)) {
        esp_wifi_disconnect(); /* timed out mid-attempt */
    }
    return false;
}

static bool join(const wifi_network_t *network)
{
    wifi_config_t config = {0};
    strlcpy((char *)config.sta.ssid, network->ssid, sizeof(config.sta.ssid));
    strlcpy((char *)config.sta.password, network->password, sizeof(config.sta.password));
    if (esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK) {
        ESP_LOGE(TAG, "\"%s\": invalid settings", network->ssid);
        return false;
    }
    for (int attempt = 1; attempt <= ATTEMPTS_PER_NETWORK; attempt++) {
        ESP_LOGI(TAG, "trying \"%s\" (attempt %d/%d)", network->ssid, attempt, ATTEMPTS_PER_NETWORK);
        if (connect_once()) {
            return true;
        }
    }
    ESP_LOGW(TAG, "could not join \"%s\"", network->ssid);
    return false;
}

static void wifi_task(void *arg)
{
    if (APP_WIFI_NETWORK_COUNT == 0) {
        ESP_LOGE(TAG, "no Wi-Fi networks configured: fill in .env and rebuild");
        vTaskDelete(NULL);
    }

    while (1) {
        /* work through the list: the first network that connects wins */
        bool joined = false;
        for (size_t i = 0; i < APP_WIFI_NETWORK_COUNT && !joined; i++) {
            joined = join(&APP_WIFI_NETWORKS[i]);
        }
        if (!joined) {
            ESP_LOGW(TAG, "no known network available, retrying in %d s", RETRY_LIST_DELAY_MS / 1000);
            vTaskDelay(pdMS_TO_TICKS(RETRY_LIST_DELAY_MS));
            continue;
        }

        /* connected: stay on this network, reconnecting to it when it drops */
        while (joined) {
            xEventGroupWaitBits(s_events, DISCONNECTED_BIT, pdFALSE, pdFALSE, portMAX_DELAY);
            joined = false;
            for (int attempt = 1; attempt <= RECONNECT_ATTEMPTS && !joined; attempt++) {
                ESP_LOGI(TAG, "reconnecting (attempt %d/%d)", attempt, RECONNECT_ATTEMPTS);
                vTaskDelay(pdMS_TO_TICKS(1000));
                joined = connect_once();
            }
        }
    }
}

void net_wifi_set_listener(net_wifi_listener_t listener, void *user_ctx)
{
    s_listener = listener;
    s_listener_ctx = user_ctx;
}

static bool s_started;
static bool s_power_save;

void net_wifi_set_power_save(bool enabled)
{
    s_power_save = enabled;
    if (s_started) {
        esp_wifi_set_ps(enabled ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
    }
}

esp_err_t net_wifi_start(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), TAG, "nvs erase");
        err = nvs_flash_init();
    }
    ESP_RETURN_ON_ERROR(err, TAG, "nvs init");

    s_events = xEventGroupCreate();
    ESP_RETURN_ON_FALSE(s_events, ESP_ERR_NO_MEM, TAG, "event group");
    notify(false);

    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif init");
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) { /* already created is fine */
        ESP_RETURN_ON_ERROR(err, TAG, "event loop");
    }
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init_config), TAG, "wifi init");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL),
                        TAG, "wifi handler");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL),
                        TAG, "ip handler");
    /* credentials come from the firmware, so nothing is stored in flash */
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "wifi storage");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "wifi mode");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "wifi start");
    /* Both boards run from a power supply. The default power saving makes them slow to
     * answer (hundreds of ms) and miss mDNS queries, which breaks the COLL -> SEC link. */
    s_started = true;
    ESP_RETURN_ON_ERROR(esp_wifi_set_ps(s_power_save ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE), TAG, "wifi power save");

    ESP_RETURN_ON_FALSE(xTaskCreate(wifi_task, "net_wifi", 4096, NULL, 4, NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "wifi task");
    return ESP_OK;
}

esp_err_t net_wifi_wait_connected(int timeout_ms)
{
    if (!s_events) {
        return ESP_ERR_INVALID_STATE;
    }
    EventBits_t bits = xEventGroupWaitBits(s_events, CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
    return (bits & CONNECTED_BIT) ? ESP_OK : ESP_ERR_TIMEOUT;
}

bool net_wifi_is_connected(void)
{
    return s_events && (xEventGroupGetBits(s_events) & CONNECTED_BIT);
}
