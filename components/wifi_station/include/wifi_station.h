/*
 * wifi_station: joins one of the known Wi-Fi networks from app_config and
 * keeps the connection up (reconnects, falls back to the next network).
 * Shared by COLL and SEC.
 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

/* Start Wi-Fi in station mode and begin connecting in the background. */
esp_err_t wifi_station_start(void);

/* Block until an IP address is obtained, or timeout_ms elapses. */
esp_err_t wifi_station_wait_connected(int timeout_ms);

bool wifi_station_is_connected(void);
