/*
 * power_link: carries power readings from COLL to SEC over the local
 * Wi-Fi network. Owns the wire format, so both sides always agree on it.
 *
 * COLL uses the sender half, SEC the receiver half. SEC announces itself
 * over mDNS (APP_SEC_HOSTNAME) and COLL looks it up, so no IP is hardcoded.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "power_reading.h"

#define POWER_LINK_PROTOCOL_VERSION  1
#define POWER_LINK_MAX_PACKET_SIZE   64

/* Wire format (pure functions, unit-testable on the host) */
size_t power_link_encode(const power_reading_t *reading, uint8_t *buf, size_t buf_size);
esp_err_t power_link_decode(const uint8_t *buf, size_t len, power_reading_t *out);

/* COLL side */
esp_err_t power_link_sender_start(void);
esp_err_t power_link_send(const power_reading_t *reading);

/* SEC side */
typedef void (*power_link_on_reading_t)(const power_reading_t *reading, void *user_ctx);
esp_err_t power_link_receiver_start(power_link_on_reading_t on_reading, void *user_ctx);
