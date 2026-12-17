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
 * Link from COLL to SEC. SEC announces this mDNS service on the local network
 * and COLL looks it up, so no address is configured. SEC_URL in .env, when not
 * empty (e.g. http://192.168.1.30), skips the lookup.
 */
#define APP_LINK_SERVICE_TYPE   "_powermeter-sec"
#define APP_LINK_SERVICE_PROTO  "_tcp"
#define APP_LINK_HOSTNAME       "powermeter-sec"   /* SEC answers as powermeter-sec.local */
#define APP_LINK_PORT           80
/* SEC stops showing a reading when nothing has arrived from COLL for this long */
#define APP_LINK_STALE_MS       10000
extern const char *const APP_SEC_URL;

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

/*
 * Overheating protection, on both boards, from the temperature of the ESP32
 * chip itself (it runs 25-35 C above the air around the board):
 *   from WARN_C      -> the temperature on the screen turns orange
 *   from REDUCE_C    -> red; the backlight is dimmed and Wi-Fi power saving is
 *                       turned on, to produce less heat
 *   from SHUTDOWN_C  -> the board sleeps for SLEEP_S seconds, then starts again
 *                       if it has cooled below WARN_C (else it sleeps again)
 * A level is left once the chip is HYSTERESIS_C below its threshold. Reducing
 * heat cools the chip by about 5 C within seconds, so the hysteresis must be
 * larger than that or the backlight would keep switching between dim and full.
 */
#define APP_TEMP_WARN_C           70
#define APP_TEMP_REDUCE_C         80
#define APP_TEMP_SHUTDOWN_C       90
#define APP_TEMP_HYSTERESIS_C     8
#define APP_TEMP_SLEEP_S          300
#define APP_TEMP_DIM_BACKLIGHT_PCT 20
