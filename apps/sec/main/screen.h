/* SEC screen: total power consumption and the share used by the Wallbox. */
#pragma once

#include "power_reading.h"
#include "wallbox.h"

void screen_init(void);
void screen_show(const power_reading_t *total, const wallbox_status_t *wallbox);
