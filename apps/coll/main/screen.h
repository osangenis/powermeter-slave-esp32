/* COLL screen: the current power meter readings. */
#pragma once

#include "power_reading.h"

void screen_init(void);
void screen_show_reading(const power_reading_t *reading);
