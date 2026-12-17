/*
 * net_wifi: joins one of the known Wi-Fi networks from app_config (.env)
 * and keeps the connection up. Networks are tried in the configured order and
 * the first one that connects wins; when the connection is lost for good the
 * list is tried again from the top. Shared by COLL and SEC.
 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

/* Called on every change between connected (has an IP address) and not connected. */
typedef void (*net_wifi_listener_t)(bool connected, void *user_ctx);

/* Set before net_wifi_start to also receive the initial state. */
void net_wifi_set_listener(net_wifi_listener_t listener, void *user_ctx);

/* Start Wi-Fi in station mode and begin connecting in the background. */
esp_err_t net_wifi_start(void);

/* Block until an IP address is obtained, or timeout_ms elapses (ESP_ERR_TIMEOUT). */
esp_err_t net_wifi_wait_connected(int timeout_ms);

bool net_wifi_is_connected(void);

/*
 * Wi-Fi power saving. Off by default: with it on the radio produces less heat,
 * but the board answers slowly and the COLL -> SEC link becomes less reliable.
 */
void net_wifi_set_power_save(bool enabled);
