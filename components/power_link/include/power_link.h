/*
 * power_link: carries power readings from COLL to SEC over the local Wi-Fi
 * network. Owns the wire format, so both sides always agree on it.
 *
 * SEC runs a small HTTP server and announces it by mDNS (service
 * APP_LINK_SERVICE_TYPE, hostname APP_LINK_HOSTNAME). COLL looks the service
 * up, so no IP is configured, and sends each reading as
 *
 *   POST /reading
 *   {"seq":1,"uptime_ms":1000,"power_w":1234.5,"voltage_v":230.1,
 *    "current_a":5.36,"energy_kwh":12.3,"demo":false}
 *
 * answered with 200 {"ok":true}. tools/simulator speaks the same protocol.
 *
 * Call net_wifi_start() before starting either half.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "power_reading.h"

#define POWER_LINK_PATH           "/reading"
#define POWER_LINK_MAX_BODY_SIZE  256

/* Wire format (pure functions). encode returns the text length, 0 if buf is too small. */
size_t power_link_encode(const power_reading_t *reading, char *buf, size_t buf_size);
esp_err_t power_link_decode(const char *json, power_reading_t *out);

/* COLL side. on_status reports whether SEC is answering; it may be NULL. */
typedef void (*power_link_on_status_t)(bool sec_alive, void *user_ctx);
esp_err_t power_link_sender_start(power_link_on_status_t on_status, void *user_ctx);
/* Queue a reading for sending. Never blocks; if SEC is slow, only the latest is kept. */
esp_err_t power_link_send(const power_reading_t *reading);

/* SEC side. on_reading is called for every reading received. */
typedef void (*power_link_on_reading_t)(const power_reading_t *reading, void *user_ctx);
esp_err_t power_link_receiver_start(power_link_on_reading_t on_reading, void *user_ctx);
