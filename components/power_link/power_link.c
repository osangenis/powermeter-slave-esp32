#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "mdns.h"
#include "app_config.h"
#include "net_wifi.h"
#include "power_link.h"

#define HTTP_TIMEOUT_MS        3000
#define MDNS_QUERY_TIMEOUT_MS  3000
#define RETRY_DELAY_MS         2000
#define WIFI_WAIT_MS           5000

static const char *TAG = "link";

/* ---------------------------------------------------------------- wire format */

size_t power_link_encode(const power_reading_t *reading, char *buf, size_t buf_size)
{
    int len = snprintf(buf, buf_size,
                       "{\"seq\":%lu,\"uptime_ms\":%lld,\"power_w\":%.1f,\"voltage_v\":%.1f,"
                       "\"current_a\":%.3f,\"energy_kwh\":%.3f,\"demo\":%s}",
                       (unsigned long)reading->sequence, (long long)reading->timestamp_ms,
                       (double)reading->power_w, (double)reading->voltage_v, (double)reading->current_a,
                       (double)reading->energy_kwh, reading->demo ? "true" : "false");
    return (len > 0 && (size_t)len < buf_size) ? (size_t)len : 0;
}

/* Point at the value of "key" in a flat JSON object, or NULL when absent. */
static const char *find_value(const char *json, const char *key)
{
    char pattern[24];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char *p = strstr(json, pattern);
    if (!p) {
        return NULL;
    }
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p != ':') {
        return NULL;
    }
    p++;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    return p;
}

static bool read_number(const char *json, const char *key, double *out)
{
    const char *value = find_value(json, key);
    if (!value) {
        return false;
    }
    char *end = NULL;
    double number = strtod(value, &end);
    if (end == value) {
        return false;
    }
    *out = number;
    return true;
}

esp_err_t power_link_decode(const char *json, power_reading_t *out)
{
    double power = 0, value = 0;
    if (!read_number(json, "power_w", &power)) {
        return ESP_ERR_INVALID_ARG; /* the one field a reading cannot do without */
    }
    memset(out, 0, sizeof(*out));
    out->power_w = (float)power;
    if (read_number(json, "seq", &value)) {
        out->sequence = (uint32_t)value;
    }
    if (read_number(json, "uptime_ms", &value)) {
        out->timestamp_ms = (int64_t)value;
    }
    if (read_number(json, "voltage_v", &value)) {
        out->voltage_v = (float)value;
    }
    if (read_number(json, "current_a", &value)) {
        out->current_a = (float)value;
    }
    if (read_number(json, "energy_kwh", &value)) {
        out->energy_kwh = (float)value;
    }
    const char *demo = find_value(json, "demo");
    out->demo = demo && strncmp(demo, "true", 4) == 0;
    return ESP_OK;
}

/* ---------------------------------------------------------------- sender (COLL) */

static TaskHandle_t s_sender_task;
static SemaphoreHandle_t s_latest_mutex;
static power_reading_t s_latest;
static power_link_on_status_t s_on_status;
static void *s_on_status_ctx;
static char s_sec_url[96]; /* empty until SEC is known */

/* Fill s_sec_url from .env, or by asking the network who offers the SEC service. */
static bool find_sec(void)
{
    if (APP_SEC_URL[0] != '\0') {
        snprintf(s_sec_url, sizeof(s_sec_url), "%s" POWER_LINK_PATH, APP_SEC_URL);
        ESP_LOGI(TAG, "SEC from .env: %s", s_sec_url);
        return true;
    }

    mdns_result_t *results = NULL;
    esp_err_t err = mdns_query_ptr(APP_LINK_SERVICE_TYPE, APP_LINK_SERVICE_PROTO, MDNS_QUERY_TIMEOUT_MS, 4, &results);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "mDNS query failed: %s", esp_err_to_name(err));
        return false;
    }
    bool found = false;
    for (mdns_result_t *r = results; r && !found; r = r->next) {
        for (mdns_ip_addr_t *a = r->addr; a && !found; a = a->next) {
            if (a->addr.type == ESP_IPADDR_TYPE_V4) {
                snprintf(s_sec_url, sizeof(s_sec_url), "http://" IPSTR ":%u" POWER_LINK_PATH,
                         IP2STR(&a->addr.u_addr.ip4), r->port);
                ESP_LOGI(TAG, "SEC found by mDNS at %s", s_sec_url);
                found = true;
            }
        }
    }
    mdns_query_results_free(results);
    if (!found) {
        ESP_LOGW(TAG, "no SEC on the network (service %s.%s)", APP_LINK_SERVICE_TYPE, APP_LINK_SERVICE_PROTO);
    }
    return found;
}

static bool post_reading(const power_reading_t *reading)
{
    char body[POWER_LINK_MAX_BODY_SIZE];
    size_t len = power_link_encode(reading, body, sizeof(body));
    if (len == 0) {
        return false;
    }
    esp_http_client_config_t config = {
        .url = s_sec_url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = HTTP_TIMEOUT_MS,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        return false;
    }
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, body, (int)len);
    esp_err_t err = esp_http_client_perform(client);
    int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "sending to SEC failed: %s", esp_err_to_name(err));
        return false;
    }
    if (status != 200) {
        ESP_LOGW(TAG, "SEC answered HTTP %d", status);
        return false;
    }
    return true;
}

static void report_status(bool alive)
{
    static int last = -1;
    if (last != (int)alive) {
        last = alive;
        ESP_LOGI(TAG, "SEC is %s", alive ? "receiving readings" : "not reachable");
        if (s_on_status) {
            s_on_status(alive, s_on_status_ctx);
        }
    }
}

static void sender_task(void *arg)
{
    report_status(false);
    while (1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY); /* wait for power_link_send */

        if (net_wifi_wait_connected(WIFI_WAIT_MS) != ESP_OK) {
            report_status(false);
            continue;
        }
        xSemaphoreTake(s_latest_mutex, portMAX_DELAY);
        power_reading_t reading = s_latest;
        xSemaphoreGive(s_latest_mutex);

        bool ok = (s_sec_url[0] != '\0' || find_sec()) && post_reading(&reading);
        report_status(ok);
        if (!ok) {
            s_sec_url[0] = '\0'; /* look SEC up again next time: it may have moved */
            vTaskDelay(pdMS_TO_TICKS(RETRY_DELAY_MS));
        }
    }
}

esp_err_t power_link_sender_start(power_link_on_status_t on_status, void *user_ctx)
{
    s_on_status = on_status;
    s_on_status_ctx = user_ctx;
    s_latest_mutex = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_latest_mutex, ESP_ERR_NO_MEM, TAG, "mutex");
    ESP_RETURN_ON_ERROR(mdns_init(), TAG, "mdns init");
    ESP_RETURN_ON_FALSE(xTaskCreate(sender_task, "link_sender", 6144, NULL, 3, &s_sender_task) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "sender task");
    return ESP_OK;
}

esp_err_t power_link_send(const power_reading_t *reading)
{
    if (!s_sender_task) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(s_latest_mutex, portMAX_DELAY);
    s_latest = *reading;
    xSemaphoreGive(s_latest_mutex);
    xTaskNotifyGive(s_sender_task);
    return ESP_OK;
}

/* ---------------------------------------------------------------- receiver (SEC) */

static power_link_on_reading_t s_on_reading;
static void *s_on_reading_ctx;

static esp_err_t reading_handler(httpd_req_t *req)
{
    char body[POWER_LINK_MAX_BODY_SIZE];
    if (req->content_len == 0 || req->content_len >= sizeof(body)) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "body missing or too large");
    }
    size_t received = 0;
    while (received < req->content_len) {
        int n = httpd_req_recv(req, body + received, req->content_len - received);
        if (n <= 0) {
            return ESP_FAIL; /* connection problem: let the server close it */
        }
        received += n;
    }
    body[received] = '\0';

    power_reading_t reading;
    if (power_link_decode(body, &reading) != ESP_OK) {
        ESP_LOGW(TAG, "ignored a malformed reading");
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "malformed reading");
    }
    s_on_reading(&reading, s_on_reading_ctx);

    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}\n");
}

esp_err_t power_link_receiver_start(power_link_on_reading_t on_reading, void *user_ctx)
{
    ESP_RETURN_ON_FALSE(on_reading, ESP_ERR_INVALID_ARG, TAG, "on_reading is required");
    s_on_reading = on_reading;
    s_on_reading_ctx = user_ctx;

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = APP_LINK_PORT;
    httpd_handle_t server = NULL;
    ESP_RETURN_ON_ERROR(httpd_start(&server, &config), TAG, "http server");
    const httpd_uri_t reading_uri = {
        .uri = POWER_LINK_PATH,
        .method = HTTP_POST,
        .handler = reading_handler,
    };
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &reading_uri), TAG, "uri handler");

    ESP_RETURN_ON_ERROR(mdns_init(), TAG, "mdns init");
    ESP_RETURN_ON_ERROR(mdns_hostname_set(APP_LINK_HOSTNAME), TAG, "mdns hostname");
    ESP_RETURN_ON_ERROR(mdns_instance_name_set("Powermeter SEC"), TAG, "mdns instance");
    ESP_RETURN_ON_ERROR(mdns_service_add(NULL, APP_LINK_SERVICE_TYPE, APP_LINK_SERVICE_PROTO, APP_LINK_PORT, NULL, 0),
                        TAG, "mdns service");
    ESP_LOGI(TAG, "listening on port %d, announced as %s.%s and %s.local",
             APP_LINK_PORT, APP_LINK_SERVICE_TYPE, APP_LINK_SERVICE_PROTO, APP_LINK_HOSTNAME);
    return ESP_OK;
}
