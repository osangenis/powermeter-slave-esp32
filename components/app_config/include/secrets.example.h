/*
 * Template for secrets.h. Copy this file to secrets.h (same folder) and
 * put the real values there. secrets.h is git-ignored.
 */
#pragma once

/* One { ssid, password } entry per known network */
#define SECRET_WIFI_NETWORKS \
    { "my-home-wifi", "change-me" }, \
    { "my-phone-hotspot", "change-me" }

/* Wallbox account, used by SEC only */
#define SECRET_WALLBOX_USER      "user@example.com"
#define SECRET_WALLBOX_PASSWORD  "change-me"
