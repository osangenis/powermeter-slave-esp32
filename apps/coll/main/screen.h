/*
 * COLL screen: the current power meter reading, as a big number inside a
 * gauge, coloured by how close it is to the contracted power.
 */
#pragma once

#include <stdbool.h>
#include "power_reading.h"

/* demo: show a "DEMO" badge so simulated values are never mistaken for real ones */
void screen_init(bool demo);
void screen_show_reading(const power_reading_t *reading);
