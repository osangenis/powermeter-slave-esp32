/*
 * wallbox: gets the charging power of the Wallbox Pulsar Max (WB). SEC only.
 *
 * Hides how the charger is reached (see the README, "Open questions"), so
 * the rest of SEC only sees wallbox_status_t.
 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

typedef struct {
    bool  charging;
    float power_w;       /* power currently drawn by the charger */
    float session_kwh;   /* energy added in the current session */
} wallbox_status_t;

typedef void (*wallbox_on_status_t)(const wallbox_status_t *status, void *user_ctx);

/* Start polling the charger; on_status is called for each update. */
esp_err_t wallbox_start(wallbox_on_status_t on_status, void *user_ctx);
