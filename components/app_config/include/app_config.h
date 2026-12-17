/*
 * app_config: compile-time configuration shared by COLL and SEC.
 *
 * Non-secret settings live here. Secrets (Wi-Fi passwords, Wallbox
 * credentials) live in secrets.h, which is not committed: copy
 * secrets.example.h to secrets.h and fill it in.
 */
#pragma once

#include <stddef.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

typedef struct {
    const char *ssid;
    const char *password;
} wifi_network_t;

/* Known Wi-Fi networks, tried in order. Defined from SECRET_WIFI_NETWORKS. */
extern const wifi_network_t APP_WIFI_NETWORKS[];
extern const size_t APP_WIFI_NETWORK_COUNT;

/*
 * Contracted power and the bands used to colour readings on both screens:
 *   below (100 - NEAR)% of the contract   -> green
 *   up to the contract                    -> orange
 *   up to (100 + OVER)% of the contract   -> red
 *   beyond that                           -> flashing red
 */
#define APP_CONTRACT_POWER_W  4600
#define APP_OVER_BAND_PCT     10
#define APP_NEAR_BAND_PCT     20

/* mDNS hostname SEC announces and COLL looks up, and the port SEC listens on */
#define APP_SEC_HOSTNAME   "powermeter-sec"
#define APP_LINK_UDP_PORT  47800
