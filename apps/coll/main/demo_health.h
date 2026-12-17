/*
 * demo_health: in demo builds, reports to the healthcheck server running on
 * a laptop (tools/healthcheck-server) every few seconds, to prove the Wi-Fi
 * connection works end to end. The server is found by mDNS, or taken from
 * DEMO_SERVER_URL in .env. The result drives the top-left link icon.
 */
#pragma once

#include "esp_err.h"

esp_err_t demo_health_start(void);

/* The latest reading, included in the next healthcheck. */
void demo_health_set_power(float watts);
