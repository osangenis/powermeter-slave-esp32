/*
 * SEC screen: the reading received from COLL on the shared gauge. A reading
 * is shown only while Wi-Fi is up and COLL is sending; otherwise the gauge is
 * empty with a status text. The Wallbox share will be added here later.
 */
#pragma once

#include <stdbool.h>
#include "power_reading.h"

void screen_init(void);
void screen_on_wifi(bool connected);
void screen_on_reading(const power_reading_t *reading);
