#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "mdns.h"
#include "app_config.h"
#include "ui_common.h"
#include "net_wifi.h"
#include "demo_health.h"

#define HEALTH_PERIOD_MS      5000
#define HTTP_TIMEOUT_MS       3000
#define MDNS_QUERY_TIMEOUT_MS 3000

static const char *TAG = "health";

static volatile float s_power_w;
static char s_server_url[96]; /* empty until the server is known */

void demo_health_set_power(float watts)
{
    s_power_w = watts;
}

/* Fill s_server_url from .env, or by asking the network who offers the demo service. */
static bool find_server(void)
{
    if (APP_DEMO_SERVER_URL[0] != '\0') {
        snprintf(s_server_url, sizeof(s_server_url), "%s/health", APP_DEMO_SERVER_URL);
        ESP_LOGI(TAG, "server from .env: %s", s_server_url);
        return true;
    }

    mdns_result_t *results = NULL;
    esp_err_t err = mdns_query_ptr(APP_DEMO_SERVICE_TYPE, APP_DEMO_SERVICE_PROTO, MDNS_QUERY_TIMEOUT_MS, 4, &results);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "mDNS query failed: %s", esp_err_to_name(err));
        return false;
    }
    bool found = false;
    for (mdns_result_t *r = results; r && !found; r = r->next) {
        for (mdns_ip_addr_t *a = r->addr; a && !found; a = a->next) {
            if (a->addr.type == ESP_IPADDR_TYPE_V4) {
                snprintf(s_server_url, sizeof(s_server_url), "http://" IPSTR ":%u/health",
                         IP2STR(&a->addr.u_addr.ip4), r->port);
                ESP_LOGI(TAG, "server found by mDNS: \"%s\" at %s",
                         r->instance_name ? r->instance_name : "?", s_server_url);
                found = true;
            }
        }
    }
    mdns_query_results_free(results);
    if (!found) {
        ESP_LOGW(TAG, "no %s.%s service on the network: is `make demo-server` running?",
                 APP_DEMO_SERVICE_TYPE, APP_DEMO_SERVICE_PROTO);
    }
    return found;
}

static bool post_health(void)
{
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    esp_netif_ip_info_t ip_info = {0};
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif) {
        esp_netif_get_ip_info(netif, &ip_info);
    }

    wifi_ap_record_t ap = {0};
    esp_wifi_sta_get_ap_info(&ap);

    char body[256];
    snprintf(body, sizeof(body),
             "{\"device\":\"coll\",\"mac\":\"" MACSTR "\",\"ip\":\"" IPSTR "\",\"ssid\":\"%s\","
             "\"rssi\":%d,\"uptime_s\":%lld,\"power_w\":%.0f}",
             MAC2STR(mac), IP2STR(&ip_info.ip), (const char *)ap.ssid, ap.rssi,
             esp_timer_get_time() / 1000000, (double)s_power_w);

    esp_http_client_config_t config = {
        .url = s_server_url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = HTTP_TIMEOUT_MS,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        return false;
    }
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, body, strlen(body));
    esp_err_t err = esp_http_client_perform(client);
    int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "healthcheck failed: %s", esp_err_to_name(err));
        return false;
    }
    if (status != 200) {
        ESP_LOGW(TAG, "healthcheck answered HTTP %d", status);
        return false;
    }
    ESP_LOGI(TAG, "healthcheck ok");
    return true;
}

static void health_task(void *arg)
{
    while (1) {
        if (net_wifi_wait_connected(HEALTH_PERIOD_MS) != ESP_OK) {
            ui_common_set_link_alive(false);
            continue;
        }
        bool ok = (s_server_url[0] != '\0' || find_server()) && post_health();
        if (!ok) {
            s_server_url[0] = '\0'; /* look the server up again next time: it may have moved */
        }
        ui_common_set_link_alive(ok);
        vTaskDelay(pdMS_TO_TICKS(HEALTH_PERIOD_MS));
    }
}

esp_err_t demo_health_start(void)
{
    esp_err_t err = mdns_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mDNS init failed: %s", esp_err_to_name(err));
        return err;
    }
    return xTaskCreate(health_task, "demo_health", 6144, NULL, 3, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
