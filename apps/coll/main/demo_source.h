/*
 * demo_source: stands in for the em112 driver in demo builds. Produces a
 * random reading every couple of seconds, spread over all four colour bands.
 */
#pragma once

#include "esp_err.h"
#include "power_reading.h"

typedef void (*demo_source_on_reading_t)(const power_reading_t *reading, void *user_ctx);

esp_err_t demo_source_start(demo_source_on_reading_t on_reading, void *user_ctx);
