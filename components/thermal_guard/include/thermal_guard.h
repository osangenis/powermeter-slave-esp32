/*
 * thermal_guard: protects the board from overheating, using the temperature of
 * the ESP32 chip. Shared by COLL and SEC. Thresholds are in app_config.h.
 *
 *   THERMAL_WARN      nothing is switched off; the screen shows it in orange
 *   THERMAL_REDUCE    backlight dimmed, Wi-Fi power saving on
 *   THERMAL_SHUTDOWN  a few seconds later the board goes to deep sleep; it
 *                     wakes up periodically and resumes once it has cooled
 */
#pragma once

#include <stdbool.h>

typedef enum {
    THERMAL_OK,
    THERMAL_WARN,
    THERMAL_REDUCE,
    THERMAL_SHUTDOWN,
} thermal_level_t;

/*
 * Call first in app_main, before the display and Wi-Fi are started: when the
 * board has just woken from an overheating sleep and is still hot, this goes
 * straight back to sleep and does not return. Otherwise it starts the
 * background check and returns.
 */
void thermal_guard_start(void);

/* Latest temperature and level. False until the first measurement. */
bool thermal_guard_get(float *celsius, thermal_level_t *level);
