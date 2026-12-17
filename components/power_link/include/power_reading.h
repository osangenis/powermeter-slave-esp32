/*
 * power_reading_t: one power meter sample. This is the data contract
 * between the meter driver, the COLL -> SEC link and both displays.
 */
#pragma once

#include <stdint.h>

typedef struct {
    uint32_t sequence;      /* increments with every reading sent by COLL */
    int64_t  timestamp_ms;  /* COLL uptime when the reading was taken */
    float    power_w;       /* active power; negative when exporting */
    float    voltage_v;
    float    current_a;
    float    energy_kwh;    /* total imported energy counter */
} power_reading_t;
