/*
 * app_config: compile-time configuration shared by COLL and SEC.
 *
 * Non-secret settings live here. Secrets (Wi-Fi networks, Wallbox account)
 * come from the git-ignored .env file at the repo root: copy .env.example
 * to .env and fill it in. They are compiled in when the firmware is built.
 */
#pragma once

#include <stddef.h>

typedef struct {
    const char *ssid;
    const char *password;
} wifi_network_t;

/* Known Wi-Fi networks from .env (WIFI_<n>_SSID / WIFI_<n>_PASSWORD), tried in order */
extern const wifi_network_t APP_WIFI_NETWORKS[];
extern const size_t APP_WIFI_NETWORK_COUNT;

/* Wallbox account from .env, used by SEC only */
extern const char *const APP_WALLBOX_USER;
extern const char *const APP_WALLBOX_PASSWORD;

/*
 * Demo healthcheck server (tools/healthcheck-server). It announces this mDNS
 * service on the local network and COLL looks it up. DEMO_SERVER_URL in .env,
 * when not empty, skips the lookup.
 */
#define APP_DEMO_SERVICE_TYPE   "_powermeter-demo"
#define APP_DEMO_SERVICE_PROTO  "_tcp"
extern const char *const APP_DEMO_SERVER_URL;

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
