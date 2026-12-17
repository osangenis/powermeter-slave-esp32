/*
 * em112: reads the Carlo Gavazzi EM112 power meter (PM). COLL only.
 *
 * Hides how the readings are obtained (see the README, "Open questions":
 * polling the meter over RS485 Modbus RTU vs. listening to the Wallbox's
 * own polling), so the rest of COLL only sees power_reading_t.
 */
#pragma once

#include "esp_err.h"
#include "power_reading.h"

typedef void (*em112_on_reading_t)(const power_reading_t *reading, void *user_ctx);

/* Start acquiring readings; on_reading is called for each new one. */
esp_err_t em112_start(em112_on_reading_t on_reading, void *user_ctx);
